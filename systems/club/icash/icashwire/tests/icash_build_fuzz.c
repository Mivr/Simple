#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/pos/catalog/catalog.h"

enum { KEYS = 10, VALUE_BYTES = 160, SCRATCH_BYTES = 4096, CANARY_BYTES = 32, CANARY = 0x5C };

static const char *const keys[KEYS] = {
    "ICASH_KEY",           "ICASH_SECRET",        "ICASH_USER",          "ICASH_WAREHOUSE",      "ICASH_DOOR_REGISTERS",
    "ICASH_BAR_REGISTERS", "ICASH_CASH_PAY_TYPES", "ICASH_CARD_PAY_TYPES", "ICASH_TIP_ITEMS",      "ICASH_RECEIPTS_FROM",
};

static const char *const defaults[KEYS] = {"k3y", "s3cret", "27", "4711", "1,5", "4", "1", "3,7", "TIP-1,9001", ""};

static char g_values[KEYS][VALUE_BYTES];
static size_t g_lens[KEYS];
static pos_slice_t g_catalog;
static icash_session_t g_session;
static icash_session_t g_before;
static char g_scratch[SCRATCH_BYTES + CANARY_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool fine) {
    if (!fine) abort();
}

static core_str_t lookup(void *ctx, core_str_t key) {
    core_str_t found = {NULL, 0};
    size_t index;
    (void)ctx;
    for (index = 0; index < KEYS; index++) {
        if (!core_str_eq(key, core_str_from_cstr(keys[index])) || g_lens[index] == 0) continue;
        found.ptr = g_values[index];
        found.len = g_lens[index];
    }
    return found;
}

static const void *slice_of(void *ctx, uint8_t slice) {
    (void)ctx;
    return slice == CLUB_SLICE_POS ? &g_catalog : NULL;
}

static void seed_catalog(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    g_catalog.items[0].key = 1;
    g_catalog.items[0].flags = POS_FLAG_LOCAL;
    memcpy(g_catalog.items[0].inv, "CLUB-1", 6);
    g_catalog.items[1].key = 2;
    g_catalog.items[1].pos_id = 41;
    g_catalog.changes[0] = (pos_change_t){1, 1, 1, 650, 9, 2, 1, POS_CHANGE_ADD, POS_STATE_WAITING, POS_FIELDS_ALL, 0,
                                          "Мохито", ""};
    g_catalog.changes[1] = (pos_change_t){2, 3, 2, 720, 12, 2, 1, POS_CHANGE_UPDATE, POS_STATE_WAITING, POS_FIELD_NAME, 1,
                                          "Лимонада", ""};
    g_catalog.next_key = 3;
    g_catalog.next_change = 3;
    g_catalog.n_items = 2;
    g_catalog.n_changes = 2;
}

static size_t take_values(const uint8_t *data, size_t size) {
    size_t position = 0, index;
    for (index = 0; index < KEYS; index++) {
        size_t len = strlen(defaults[index]);
        memcpy(g_values[index], defaults[index], len);
        g_lens[index] = len;
    }
    for (index = 0; index < KEYS && position < size; index++) {
        size_t len = data[position++] % VALUE_BYTES;
        if (len == 0) continue;
        if (len > size - position) len = size - position;
        memcpy(g_values[index], data + position, len);
        g_lens[index] = len == 1 && data[position] == '-' ? 0 : len;
        position += len;
    }
    return position;
}

static bool form_byte(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-' || byte == '.' ||
           byte == '_' || byte == '~' || byte == '%' || byte == '&' || byte == '=';
}

static bool inside(core_str_t text) {
    return text.len == 0 || (text.ptr >= g_scratch && text.ptr + text.len <= g_scratch + SCRATCH_BYTES);
}

static void check_request(const club_request_t *request) {
    size_t index;
    require(inside(request->method) && inside(request->host) && inside(request->path) && inside(request->body));
    require(inside(request->content_type) && request->authorization.len == 0);
    require(core_str_eq(request->method, core_str_from_cstr("POST")));
    require(core_str_eq(request->host, core_str_from_cstr(icash_host)));
    for (index = 0; index < request->body.len; index++) require(form_byte(request->body.ptr[index]));
    require(g_session.last_nonce > g_before.last_nonce || g_session.last_nonce >= 1);
    require(g_session.state == g_before.state || g_session.state == ICASH_SESSION_LOGIN_SENT);
}

static void shape_wanted(club_net_wanted_t *wanted, uint8_t mode) {
    icash_arg_t arg;
    if ((mode & 1) == 0) return;
    wanted->adapter = CLUB_ADAPTER_ICASH;
    wanted->op = (uint16_t)(wanted->op % 9);
    memcpy(&arg, wanted->arg, sizeof arg);
    if (mode & 2) arg.now_utc = 1764964800 + (arg.now_utc & 0xFFFFFF);
    if (mode & 4) arg.from_utc &= 0xFFFFFFF;
    if (mode & 8) arg.id = 1 + (arg.id & 3);
    if (mode & 8) arg.rev = 1 + (arg.rev & 3);
    memcpy(wanted->arg, &arg, sizeof arg);
}

static void shape_session(icash_session_t *session, uint8_t mode) {
    if ((mode & 16) == 0) return;
    session->state = (uint8_t)(session->state % 3);
    session->ses_len = (uint8_t)(session->ses_len % (ICASH_SES_BYTES + 2));
    if (mode & 32) session->last_nonce = 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    club_config_t config = {NULL, lookup};
    club_slices_t slices = {NULL, slice_of};
    club_net_wanted_t wanted;
    club_request_t request;
    core_buf_t scratch;
    size_t position, cap, index;
    if (size < sizeof wanted + sizeof g_session + 2) return 0;
    seed_catalog();
    memcpy(&wanted, data, sizeof wanted);
    shape_wanted(&wanted, data[sizeof wanted]);
    memcpy(&g_session, data + sizeof wanted, sizeof g_session);
    shape_session(&g_session, data[sizeof wanted]);
    g_before = g_session;
    cap = 64 + (size_t)data[sizeof wanted + sizeof g_session] * 16;
    position = sizeof wanted + sizeof g_session + 1;
    position += take_values(data + position, size - position);
    memset(g_scratch, CANARY, sizeof g_scratch);
    require(core_buf_init(&scratch, g_scratch, cap < SCRATCH_BYTES ? cap : SCRATCH_BYTES));
    if (icash_build(&g_session, &config, &slices, &wanted, &scratch, &request)) {
        check_request(&request);
    } else {
        require(memcmp(&g_session, &g_before, sizeof g_session) == 0);
    }
    for (index = SCRATCH_BYTES; index < sizeof g_scratch; index++) require((uint8_t)g_scratch[index] == CANARY);
    return 0;
}
