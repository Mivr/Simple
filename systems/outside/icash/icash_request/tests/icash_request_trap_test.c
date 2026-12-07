#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_direct.h"

enum { STATES = 4, IDS = 3, GROUP_PICKS = 3, OPERATIONS = 256, AFTER_SES = 3 };

typedef struct trap_counts {
    uint32_t built;
    uint32_t group_adds;
    uint32_t group_updates;
    uint32_t group_lists;
} trap_counts;

static const char *const allowed_methods[] = {
    "login",         "get-sale-items",   "operations-list",      "get-operation",
    "add-sale-item", "update-sale-item", "get-sale-item-groups", "add-sale-item-group",
};

static const direct_setup full = {.scratch_bytes = sizeof(icash_request_scratch), .reads = 2};
static bench_sent sent;

static bool allowed_path(core_str_t path) {
    char whole[64];
    for (size_t index = 0; index < sizeof allowed_methods / sizeof allowed_methods[0]; index++) {
        whole[0] = '\0';
        strncat(whole, "/clientapi/v1/", sizeof whole - 1u);
        strncat(whole, allowed_methods[index], sizeof whole - strlen(whole) - 1u);
        if (icash_request_bench_is(path, whole)) return true;
    }
    return false;
}

static bool names_edit(core_str_t text) { return core_str_find(text, core_str_from_cstr("edit-")) != CORE_NPOS; }

static bool request_names_edit(void) {
    const bench_parts *parts = &sent.parts;
    if (names_edit(parts->method) || names_edit(parts->host) || names_edit(parts->path) || names_edit(parts->type)) {
        return true;
    }
    return names_edit(parts->capture) || names_edit(parts->body) || names_edit(sent.path) || names_edit(sent.body);
}

static bool next_field(core_str_t *rest, core_str_t *field) {
    core_str_t whole = *rest;
    if (whole.len == 0) return false;
    if (core_str_split_once(whole, core_str_from_cstr("&"), field, rest)) return true;
    *field = whole;
    rest->len = 0;
    return true;
}

static bool update_fields_follow_ses(core_str_t body) {
    static const char *const after_ses[AFTER_SES] = {"EditSaleItemGroupID=", "SaleItemGroupName=", "SaleItemGroupOrder="};
    core_str_t rest = body, field;
    bool found = false;
    while (!found && next_field(&rest, &field)) found = core_str_starts_with(field, core_str_from_cstr("ses="));
    for (size_t index = 0; found && index < AFTER_SES; index++) {
        found = next_field(&rest, &field) && core_str_starts_with(field, core_str_from_cstr(after_ses[index]));
    }
    return found && rest.len == 0;
}

static icash_request_session state_of(uint8_t pick) {
    icash_request_session image;
    memset(&image, 0, sizeof image);
    image.session = pick == 1 ? (uint8_t)ICASH_REQUEST_SESSION_OPEN : (uint8_t)ICASH_REQUEST_SESSION_NONE;
    image.failed = pick == 2 ? 1u : 0u;
    image.login_open = pick == 3 ? 1u : 0u;
    image.failure_outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    return image;
}

static bool counted(uint16_t operation, trap_counts *counts) {
    bool login = icash_request_bench_is(sent.path, "/clientapi/v1/login");
    counts->built++;
    if (!allowed_path(sent.path) || request_names_edit()) return false;
    if (!login && operation == ICASH_OP_GROUPS) counts->group_lists++;
    if (!login && operation == ICASH_OP_GROUP_ADD) counts->group_adds++;
    if (login || operation != ICASH_OP_GROUP_UPDATE) return true;
    counts->group_updates++;
    return icash_request_bench_is(sent.path, "/clientapi/v1/add-sale-item-group") && update_fields_follow_ses(sent.body);
}

static bool trap_build_ok(uint16_t operation, const icash_arg *arg, uint8_t pick, trap_counts *counts) {
    outcall_go outgoing = bench_go_of(operation, arg);
    *direct_session() = state_of(pick);
    if (!icash_request_direct_go(&outgoing, &full)) return false;
    if (direct_outputs() == 0 || direct_output_at(0).kind != ICASH_OUTCALL_REQUEST) return true;
    return icash_request_direct_sent(&sent) && counted(operation, counts);
}

static bool every_state_ok(uint16_t operation, const icash_arg *arg, trap_counts *counts) {
    for (uint8_t pick = 0; pick < STATES; pick++) {
        if (!trap_build_ok(operation, arg, pick, counts)) return false;
    }
    return true;
}

static bool trap_op_ok(uint16_t operation, trap_counts *counts) {
    static const uint32_t groups[GROUP_PICKS] = {0, FX_DRINKS, FX_COFFEE};
    icash_arg arg = icash_request_bench_arg();
    for (uint32_t identity = 1; identity <= IDS; identity++) {
        for (uint32_t group = 0; group < GROUP_PICKS; group++) {
            arg.item_id = identity;
            arg.rev = 1;
            arg.group = groups[group];
            if (!every_state_ok(operation, &arg, counts)) return false;
        }
    }
    return true;
}

static bool open_trap_catalog(void) {
    pos_category_change_set add = fx_category_of(1, POS_GROUP_LOCAL + 1u, 15, POS_CATEGORY_FIELDS_ALL);
    pos_category_change_set rename = fx_category_of(2, FX_DRINKS, 0, POS_CATEGORY_FIELD_NAME);
    pos_change_set price = {.mask = POS_FIELD_PRICE, .price_cents = 280};
    if (!icash_request_bench_open() || !fx_group(FX_DRINKS, "Напитки", -3, 0) || !fx_group(FX_COFFEE, "Кафе", 4, 0)) return false;
    if (!fx_category(&add, POS_CHANGE_ADD, "Шотове") || !fx_category(&rename, POS_CHANGE_UPDATE, "Коктейли")) return false;
    if (fx_add(3, 3, "Мохито", 650) != 3 || !fx_item(52, 52) || fx_update(1, 52, &price, NULL) != 1) return false;
    icash_request_direct_open();
    direct_set_money(icash_request_bench_money());
    return true;
}

static void t_no_request_of_any_op_or_session_names_edit_sale_item_group(ctest_t *test) {
    trap_counts counts;
    memset(&counts, 0, sizeof counts);
    CHECK(test, open_trap_catalog());
    for (uint32_t operation = 0; operation < OPERATIONS; operation++) CHECK(test, trap_op_ok((uint16_t)operation, &counts));
    CHECK(test, counts.built > 0);
    CHECK_EQ_U64(test, counts.group_lists, IDS * GROUP_PICKS);
    CHECK_EQ_U64(test, counts.group_adds, 1);
    CHECK_EQ_U64(test, counts.group_updates, 1);
}

CTEST_SUITE("icash_request_trap", {"no_request_of_any_op_or_session_names_edit_sale_item_group",
                                   t_no_request_of_any_op_or_session_names_edit_sale_item_group})
