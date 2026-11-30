#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/pos/catalog/catalog.h"

enum { ARENA_BYTES = 32768, COMMANDS_CAP = 4096, HEADER_BYTES = 3, CANARY = 0xA5, CANARY_BYTES = 16, WRAP_BYTES = 70000 };

typedef struct {
    const char *key;
    const char *value;
} pair_t;

static const pair_t pairs[] = {
    {"ICASH_DOOR_REGISTERS", "1,5"}, {"ICASH_BAR_REGISTERS", "4"}, {"ICASH_CASH_PAY_TYPES", "1"},
    {"ICASH_CARD_PAY_TYPES", "3,7"}, {"ICASH_TIP_ITEMS", "TIP-1,9001"},
};

static _Alignas(64) unsigned char g_arena[ARENA_BYTES];
static char g_wrapped[WRAP_BYTES];
static const char list_head[] = "{\"status\":1,\"data\":{\"TotalRecords\":150,\"Data\":[";
static const char receipt_head[] = "{\"status\":1,\"data\":{\"OperationID\":5021,";
static const char write_head[] = "{\"status\":1,\"data\":{";
static const char tail[] = "]}}";
static const char receipt_tail[] = "}}";
static icash_session_t g_session;
static icash_map_t g_map;
static size_t g_commands;
static size_t g_category_dones;
static uint16_t g_op;
static icash_arg_t g_arg;
static bool g_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool fine) {
    if (!fine) abort();
}

static core_str_t lookup(void *ctx, core_str_t key) {
    core_str_t none = {NULL, 0};
    size_t index;
    (void)ctx;
    for (index = 0; index < sizeof pairs / sizeof pairs[0]; index++) {
        if (core_str_eq(key, core_str_from_cstr(pairs[index].key))) return core_str_from_cstr(pairs[index].value);
    }
    return none;
}

static const ev_type_t *row_of(uint16_t type) {
    size_t index;
    if (pos_type(type) != NULL) return pos_type(type);
    for (index = 0; index < sales_n_types; index++) {
        if (sales_types[index].id == type) return &sales_types[index];
    }
    return icash_type(type);
}

static bool issued_type(uint16_t type) {
    bool product = type >= POS_PUT_ITEM && type <= POS_CHANGE_REFUSED;
    bool category = type >= POS_PUT_CATEGORY && type <= POS_CATEGORY_REFUSED;
    return product || category || type == SALES_PUT_RECEIPT || type == SALES_PUT_TAKEN_UP_TO || type == ICASH_LISTED;
}

static bool group_write(uint16_t operation) {
    return operation == ICASH_OP_GROUP_ADD || operation == ICASH_OP_GROUP_UPDATE;
}

static bool outside_id(uint32_t group) {
    return group >= 1 && group <= ICASH_GROUP_ID_MAX;
}

static void check_category_name(const uint8_t *payload) {
    pos_group_t name;
    memcpy(&name, payload, sizeof name);
    require(g_op == ICASH_OP_GROUPS && outside_id(name.group) && (name.flags & ~POS_FLAG_NAME_CUT) == 0);
    require(name.reserved[0] == 0 && name.reserved[1] == 0 && name.reserved[2] == 0);
}

static void check_put_category(const uint8_t *payload) {
    pos_put_category_t put;
    memcpy(&put, payload, sizeof put);
    require(g_op == ICASH_OP_GROUPS && outside_id(put.group) && put.prev_group <= ICASH_GROUP_ID_MAX);
    require(put.stand <= ICASH_GROUP_ID_MAX && (put.stand != 0 || put.stand_name[0] == 0));
    require((put.flags & ~(POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT)) == 0);
    require(put.stand == 0 || (put.flags & POS_CATEGORY_FLAG_EXTRAS) != 0);
}

static void check_category_done(const uint8_t *payload) {
    pos_category_done_t done;
    memcpy(&done, payload, sizeof done);
    require(group_write(g_op) && done.change == g_arg.id && done.rev == g_arg.rev && done.reserved == 0);
    require(g_op == ICASH_OP_GROUP_ADD ? outside_id(done.group) : done.group == 0);
    g_category_dones++;
}

static void check_category_command(uint16_t type, const uint8_t *payload) {
    pos_categories_complete_t complete;
    if (type == POS_PUT_CATEGORY_NAME) check_category_name(payload);
    if (type == POS_PUT_CATEGORY) check_put_category(payload);
    if (type == POS_CATEGORY_DONE) check_category_done(payload);
    if (type == POS_CATEGORY_REFUSED) require(group_write(g_op));
    if (type == POS_CHANGE_DONE || type == POS_CHANGE_REFUSED) require(g_op == ICASH_OP_ADD || g_op == ICASH_OP_UPDATE);
    if (type != POS_CATEGORIES_COMPLETE) return;
    memcpy(&complete, payload, sizeof complete);
    require(g_op == ICASH_OP_GROUPS && complete.last_group <= ICASH_GROUP_ID_MAX);
}

static bool record(void *ctx, const ev_t *command) {
    const ev_type_t *row = row_of(command->h.type);
    uint8_t payload[EV_PAYLOAD_BYTES];
    (void)ctx;
    require(row != NULL && issued_type(command->h.type) && row->cls == EV_EPHEMERAL);
    require(ev_get(command, row, payload, row->payload));
    check_category_command(command->h.type, payload);
    g_commands++;
    return g_commands % 97 != 0 && g_commands < COMMANDS_CAP;
}

static void prepare(void) {
    club_config_t config = {NULL, lookup};
    require(icash_map_load(&config, &g_map));
    g_ready = true;
}

static void seed_session(uint8_t flags) {
    memset(&g_session, 0, sizeof g_session);
    g_session.map = g_map;
    g_session.state = (uint8_t)(flags % 3);
    g_session.last_nonce = flags & 0x80 ? INT64_MAX - 5 : 1764964800;
    if (g_session.state != ICASH_SESSION_OPEN) return;
    g_session.ses_len = 32;
    memset(g_session.ses, 'a', g_session.ses_len);
}

static uint16_t http_of(uint8_t pick) {
    static const uint16_t statuses[] = {200, 200, 200, 200, 429, 401, 403, 500};
    return statuses[pick % 8];
}

static void check_done(const uint8_t done[CLUB_NET_DONE_ARG_BYTES], club_net_outcome_t outcome) {
    icash_done_t decoded;
    memcpy(&decoded, done, sizeof decoded);
    require(decoded.answer >= ICASH_ANSWER_DATA && decoded.answer <= ICASH_ANSWER_HTTP_ERROR);
    require(outcome <= CLUB_NET_LIMITED);
    require(decoded.status <= SALES_STATUS_VOID);
    require((decoded.flags & ~(ICASH_DONE_END | ICASH_DONE_UNSORTED)) == 0);
    require(decoded.answer != ICASH_ANSWER_MALFORMED || outcome == CLUB_NET_BAD_ANSWER);
    require(g_session.state <= ICASH_SESSION_OPEN && g_session.ses_len <= ICASH_SES_BYTES);
    require(memcmp(&g_session.map, &g_map, sizeof g_map) == 0);
}

static core_str_t wrap(const char *head, const char *end, const uint8_t *data, size_t size) {
    core_str_t body = {g_wrapped, 0};
    size_t head_len = strlen(head), end_len = strlen(end);
    if (head_len + size + end_len > sizeof g_wrapped) size = sizeof g_wrapped - head_len - end_len;
    memcpy(g_wrapped, head, head_len);
    memcpy(g_wrapped + head_len, data, size);
    memcpy(g_wrapped + head_len + size, end, end_len);
    body.len = head_len + size + end_len;
    return body;
}

static const char *const write_ids[] = {"74", "\"74\"", "31", "0", "2147483648", "\"x\"", "null", "-5"};
static const char *const write_modes[] = {"\"created\"", "\"updated\"", "\"Created\"", "1"};
static const char *const row_extras[] = {
    "", ",\"SaleItemGroupComment\":\"x\"", ",\"SaleItemGroupImage\":\"y\"", ",\"SaleItemGroupColor\":\"v\"",
    ",\"SaleItemGroupColor\":0", ",\"SaleItemGroupBulmarDebitSmetka\":\"602\"", ",\"SaleItemGroupName\":\"b\"", ",\"x\":[{}]",
};
static size_t g_len;
static char g_row[512];

static void append(const char *text) {
    size_t len = strlen(text);
    if (g_len + len > sizeof g_wrapped) return;
    memcpy(g_wrapped + g_len, text, len);
    g_len += len;
}

static uint8_t byte_at(const uint8_t *data, size_t size, size_t index) {
    return index < size ? data[index] : 0;
}

static core_str_t canned_write(const uint8_t *data, size_t size) {
    core_str_t body = {g_wrapped, 0};
    uint8_t pick = byte_at(data, size, 0);
    g_len = 0;
    append((pick & 1) != 0 ? "{\"status\":0,\"error_message\":\"x\",\"data\":{" : "{\"status\":1,\"data\":{");
    if ((pick & 2) != 0) append("\"SaleItemGroupID\":");
    if ((pick & 2) != 0) append(write_ids[(pick >> 2) & 7]);
    if ((pick & 0x22) == 0x22) append(",");
    if ((pick & 0x20) != 0) append("\"mode\":");
    if ((pick & 0x20) != 0) append(write_modes[(pick >> 6) & 3]);
    append("}}");
    body.len = g_len;
    return body;
}

static void append_row(const uint8_t *row, bool first) {
    static const char *const stand_ids[] = {"null", "0", "1", "\"2\""};
    bool long_name = (row[3] & 0x80) != 0;
    int len = snprintf(g_row, sizeof g_row,
                       "%s{\"SaleItemGroupID\":%s%u%s,\"SaleItemGroupName\":\"%s\",\"SaleItemGroupStandID\":%s,"
                       "\"StandName\":%s,\"SaleItemGroupOrder\":%d%s}",
                       first ? "" : ",", (row[0] & 0x80) != 0 ? "\"" : "", (unsigned)(row[0] & 0x7F) * 3u,
                       (row[0] & 0x80) != 0 ? "\"" : "",
                       long_name ? "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ" : "Група", stand_ids[row[2] & 3],
                       (row[2] & 0x10) != 0 ? "\"Бар\"" : "null", (int)(int8_t)row[1], row_extras[row[3] & 7]);
    if (len > 0 && (size_t)len < sizeof g_row) append(g_row);
}

static core_str_t canned_groups(const uint8_t *data, size_t size) {
    core_str_t body = {g_wrapped, 0};
    size_t rows = byte_at(data, size, 0) % 16u, index;
    g_len = 0;
    append(list_head);
    for (index = 0; index < rows && 1u + 4u * index + 4u <= size; index++) append_row(data + 1u + 4u * index, index == 0);
    append(tail);
    body.len = g_len;
    return body;
}

static core_str_t body_of(uint8_t mode, uint16_t operation, const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    if ((mode & 0x30) == 0) return raw;
    if ((mode & 0x30) == 0x30 && group_write(operation)) return canned_write(data, size);
    if ((mode & 0x30) == 0x30 && operation == ICASH_OP_GROUPS) return canned_groups(data, size);
    if (operation == ICASH_OP_RECEIPT) return wrap(receipt_head, receipt_tail, data, size);
    if (group_write(operation)) return wrap(write_head, receipt_tail, data, size);
    return wrap(list_head, tail, data, size);
}

static void check_write_outcome(const uint8_t done[CLUB_NET_DONE_ARG_BYTES], club_net_outcome_t outcome) {
    icash_done_t decoded;
    memcpy(&decoded, done, sizeof decoded);
    if (!group_write(g_op)) return;
    require(g_category_dones <= 1);
    require(outcome != CLUB_NET_OK || decoded.answer != ICASH_ANSWER_CHANGE_DONE || g_category_dones == 1);
    require(g_category_dones == 0 || decoded.answer == ICASH_ANSWER_CHANGE_DONE || decoded.answer == ICASH_ANSWER_MALFORMED);
    require(g_op != ICASH_OP_GROUP_UPDATE || decoded.pos_id == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    club_net_wanted_t wanted;
    icash_arg_t arg;
    club_commands_t out = {NULL, record};
    core_arena_t arena;
    uint8_t done[CLUB_NET_DONE_ARG_BYTES + CANARY_BYTES];
    core_str_t body;
    club_net_outcome_t outcome;
    size_t index;
    if (!g_ready) prepare();
    if (size < HEADER_BYTES) return 0;
    seed_session(data[1]);
    memset(&wanted, 0, sizeof wanted);
    memset(&arg, 0, sizeof arg);
    arg.now_utc = 1764964800;
    arg.prev_id = data[2] & 1 ? 40 : 0;
    arg.flags = data[2] & 2 ? ICASH_ARG_UNSORTED : 0;
    arg.mark_utc = data[2] & 4 ? 1764900000 : 0;
    arg.id = data[2] & 8 ? 5021 : 7;
    arg.rev = 3;
    arg.group = data[2] & 0x40 ? 74 : 0;
    arg.count = data[2] & 0x80 ? 200 : 0;
    wanted.op = (uint16_t)(1 + data[0] % 10);
    wanted.adapter = CLUB_ADAPTER_ICASH;
    memcpy(wanted.arg, &arg, sizeof arg);
    body = body_of(data[2], wanted.op, data + HEADER_BYTES, size - HEADER_BYTES);
    require(core_arena_init(&arena, g_arena, sizeof g_arena));
    memset(done, CANARY, sizeof done);
    g_commands = 0;
    g_category_dones = 0;
    g_op = wanted.op;
    g_arg = arg;
    outcome = icash_parse(&g_session, &wanted, http_of(data[0] >> 3), body, &arena, &out, done);
    check_write_outcome(done, outcome);
    for (index = CLUB_NET_DONE_ARG_BYTES; index < sizeof done; index++) require(done[index] == CANARY);
    check_done(done, outcome);
    require(core_arena_used(&arena) == 0);
    return 0;
}
