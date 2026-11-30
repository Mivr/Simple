#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/pos/catalog/catalog.h"

enum { KEYS = 10, VALUE_BYTES = 160, SCRATCH_BYTES = 4096, CANARY_BYTES = 32, CANARY = 0x5C, NUMBER_BYTES = 48 };

static const char *const allowed_methods[] = {
    "login",         "get-sale-items",   "operations-list",      "get-operation",
    "add-sale-item", "update-sale-item", "get-sale-item-groups", "add-sale-item-group",
};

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

static void seed_categories(uint32_t bits) {
    pos_category_t *update = &g_catalog.categories.entries[0];
    pos_category_t *add = &g_catalog.categories.entries[1];
    g_catalog.groups[0] = (pos_group_t){74, 0, {0}, "Коктейли"};
    g_catalog.groups[1] = (pos_group_t){POS_GROUP_LOCAL + 1u, 0, {0}, ""};
    *update = (pos_category_t){0, -7, 0, 1, 1, 0, POS_CATEGORY_FLAG_LISTED, POS_CHANGE_UPDATE, POS_STATE_WAITING,
                               POS_CATEGORY_FIELD_NAME, {0}, "", "Шотове", ""};
    *add = (pos_category_t){1, 0, 0, 2, 1, 15, POS_CATEGORY_FLAG_LOCAL, POS_CHANGE_ADD, POS_STATE_WAITING,
                            POS_CATEGORY_FIELDS_ALL, {0}, "", "Ново", ""};
    g_catalog.n_groups = 2;
    g_catalog.categories.next_key = 2;
    g_catalog.categories.next_change = 3;
    g_catalog.categories.n_changes = 2;
    if ((bits & 1u) == 0) return;
    update->flags = (uint8_t)((bits >> 1) & 0x1Fu);
    update->mask = (uint8_t)((bits >> 6) & 3u);
    update->state = (uint8_t)((bits >> 8) & 3u);
    update->kind = (uint8_t)((bits >> 10) & 3u);
    update->order = (int32_t)(bits >> 12) - (int32_t)0x80000;
    add->mask = (uint8_t)((bits >> 3) & 3u);
    g_catalog.groups[0].flags = (bits & 0x80000000u) != 0 ? POS_FLAG_NAME_CUT : 0;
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

static bool names_edit(core_str_t text) {
    return core_str_find(text, core_str_from_cstr("edit-")) != CORE_NPOS;
}

static bool allowed_path(core_str_t path) {
    core_str_t prefix = core_str_from_cstr("/clientapi/v1/"), method;
    size_t index;
    if (!core_str_starts_with(path, prefix)) return false;
    method.ptr = path.ptr + prefix.len;
    method.len = path.len - prefix.len;
    for (index = 0; index < sizeof allowed_methods / sizeof allowed_methods[0]; index++) {
        if (core_str_eq(method, core_str_from_cstr(allowed_methods[index]))) return true;
    }
    return false;
}

static bool next_field(core_str_t *rest, core_str_t *field) {
    core_str_t whole = *rest;
    if (whole.len == 0) return false;
    if (core_str_split_once(whole, core_str_from_cstr("&"), field, rest)) return true;
    *field = whole;
    rest->len = 0;
    return true;
}

static int hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
    return -1;
}

static bool decoded_is(core_str_t encoded, core_str_t expected) {
    size_t from = 0, to = 0;
    while (from < encoded.len) {
        char byte = encoded.ptr[from++];
        if (byte == '%') {
            require(from + 2u <= encoded.len && hex_value(encoded.ptr[from]) >= 0 && hex_value(encoded.ptr[from + 1u]) >= 0);
            byte = (char)(hex_value(encoded.ptr[from]) * 16 + hex_value(encoded.ptr[from + 1u]));
            from += 2u;
        }
        if (to >= expected.len || expected.ptr[to++] != byte) return false;
    }
    return to == expected.len;
}

static core_str_t value_of(core_str_t field, const char *name) {
    core_str_t key = core_str_from_cstr(name), value = {NULL, 0};
    require(core_str_starts_with(field, key) && field.len > key.len && field.ptr[key.len] == '=');
    value.ptr = field.ptr + key.len + 1u;
    value.len = field.len - key.len - 1u;
    return value;
}

static void require_number(core_str_t field, const char *name, int64_t number) {
    char text[NUMBER_BYTES];
    int len = snprintf(text, sizeof text, "%lld", (long long)number);
    core_str_t expected = {text, (size_t)len};
    require(len > 0 && core_str_eq(value_of(field, name), expected));
}

static core_str_t fields_after_ses(core_str_t body) {
    core_str_t rest = body, field;
    while (next_field(&rest, &field)) {
        if (core_str_starts_with(field, core_str_from_cstr("ses="))) return rest;
    }
    abort();
}

static void check_group_write(uint16_t operation, core_str_t body, const icash_arg_t *arg) {
    pos_category_push_t push;
    core_str_t rest = fields_after_ses(body), field;
    require(pos_category_push(&g_catalog, arg->id, &push) && push.pushable && push.state == POS_STATE_WAITING);
    require(push.rev == arg->rev && push.kind == (operation == ICASH_OP_GROUP_ADD ? POS_CHANGE_ADD : POS_CHANGE_UPDATE));
    if (operation == ICASH_OP_GROUP_UPDATE) {
        require(next_field(&rest, &field) && push.group == arg->group && push.group != 0);
        require_number(field, "EditSaleItemGroupID", push.group);
    }
    require(next_field(&rest, &field) && decoded_is(value_of(field, "SaleItemGroupName"), push.name));
    if (operation == ICASH_OP_GROUP_UPDATE || push.send_order) {
        require(next_field(&rest, &field));
        require_number(field, "SaleItemGroupOrder", push.order);
    }
    require(rest.len == 0);
}

static void check_request(const club_request_t *request, const club_net_wanted_t *wanted) {
    icash_arg_t arg;
    size_t index;
    require(allowed_path(request->path) && !names_edit(request->path) && !names_edit(request->method));
    require(!names_edit(request->host) && !names_edit(request->content_type));
    memcpy(&arg, wanted->arg, sizeof arg);
    if (!core_str_eq(request->path, core_str_from_cstr("/clientapi/v1/login")) &&
        (wanted->op == ICASH_OP_GROUP_ADD || wanted->op == ICASH_OP_GROUP_UPDATE)) {
        check_group_write(wanted->op, request->body, &arg);
    }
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
    wanted->op = (uint16_t)(wanted->op % 11);
    memcpy(&arg, wanted->arg, sizeof arg);
    if (mode & 2) arg.now_utc = 1764964800 + (arg.now_utc & 0xFFFFFF);
    if (mode & 4) arg.from_utc &= 0xFFFFFFF;
    if (mode & 8) arg.id = 1 + (arg.id & 3);
    if (mode & 8) arg.rev = 1 + (arg.rev & 3);
    if (mode & 8) arg.group = (arg.group & 1) != 0 ? 74 : 0;
    memcpy(wanted->arg, &arg, sizeof arg);
}

static void shape_session(icash_session_t *session, uint8_t mode) {
    if ((mode & 16) == 0) return;
    session->state = (uint8_t)(session->state % 3);
    session->ses_len = (uint8_t)(session->ses_len % (ICASH_SES_BYTES + 2));
    if (mode & 32) session->last_nonce = 0;
    if ((mode & 128) == 0) return;
    session->state = ICASH_SESSION_OPEN;
    session->ses_len = 32;
    memset(session->ses, 'a', session->ses_len);
}

static uint32_t category_bits(const club_net_wanted_t *wanted) {
    icash_arg_t arg;
    memcpy(&arg, wanted->arg, sizeof arg);
    return arg.reserved2;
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
    seed_categories(category_bits(&wanted));
    shape_wanted(&wanted, data[sizeof wanted]);
    memcpy(&g_session, data + sizeof wanted, sizeof g_session);
    shape_session(&g_session, data[sizeof wanted]);
    g_before = g_session;
    cap = 64 + (size_t)data[sizeof wanted + sizeof g_session] * 16;
    position = sizeof wanted + sizeof g_session + 1;
    position += take_values(data + position, (data[sizeof wanted] & 64) != 0 ? 0 : size - position);
    memset(g_scratch, CANARY, sizeof g_scratch);
    require(core_buf_init(&scratch, g_scratch, cap < SCRATCH_BYTES ? cap : SCRATCH_BYTES));
    if (icash_build(&g_session, &config, &slices, &wanted, &scratch, &request)) {
        check_request(&request, &wanted);
    } else {
        require(memcmp(&g_session, &g_before, sizeof g_session) == 0);
    }
    for (index = SCRATCH_BYTES; index < sizeof g_scratch; index++) require((uint8_t)g_scratch[index] == CANARY);
    return 0;
}
