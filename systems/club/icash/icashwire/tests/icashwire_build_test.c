#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

static icash_session_t g_session;

static const char head[] = "api_key=k3y&nonce=1764964800&signature="
                           "AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A";
static const char ses[] = "&ses=0a1b2c3d4e5f60718293a4b5c6d7e8f9";
static const char sell[] = "&OperationType=Sell%2CReturnClient";
static const char mojito[] = "%D0%9C%D0%BE%D1%85%D0%B8%D1%82%D0%BE";

static char g_expected[2048];

static const char *body(const char *const *parts, size_t count) {
    size_t index;
    g_expected[0] = 0;
    for (index = 0; index < count; index++) strncat(g_expected, parts[index], sizeof g_expected - strlen(g_expected) - 1u);
    return g_expected;
}

static bool built_as(uint16_t operation, const icash_arg_t *arg, const char *path, const char *const *parts, size_t count) {
    club_request_t request;
    icashfx_session_open(&g_session);
    return icashfx_build(&g_session, operation, arg, &request) && icashfx_request_is(&request, path, body(parts, count));
}

static void t_login_replaces_the_wanted_op_while_no_session_is_open(ctest_t *t) {
    club_request_t request;
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, "&WareHouseID=4711&UserID=27"};
    memset(&g_session, 0, sizeof g_session);
    CHECK(t, icashfx_build(&g_session, ICASH_OP_ITEMS, &arg, &request));
    CHECK(t, icashfx_request_is(&request, "login", body(parts, 2)));
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_LOGIN_SENT);
    CHECK_EQ_I64(t, g_session.last_nonce, ICASHFX_NOW);
    CHECK_EQ_U64(t, g_session.map.n_door, 2);
    CHECK_EQ_U64(t, g_session.map.door[1], 5);
    CHECK_EQ_U64(t, g_session.map.n_tip, 2);
    CHECK_EQ_MEM(t, g_session.map.tip[1], g_session.map.tip_len[1], "9001", 4);
}

static void t_an_open_state_without_a_session_value_logs_in(ctest_t *t) {
    club_request_t request;
    icash_arg_t arg = icashfx_arg();
    icashfx_session_open(&g_session);
    g_session.ses_len = 0;
    CHECK(t, icashfx_build(&g_session, ICASH_OP_OPEN, &arg, &request));
    CHECK(t, icashfx_is(request.path, "/clientapi/v1/login"));
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_LOGIN_SENT);
}

static void t_items_page_sorts_by_id_unless_sort_is_off(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *sorted[] = {head, ses, "&sort=SaleItemID&order=ASC&offset=0&count=100"};
    const char *unsorted[] = {head, ses, "&offset=200&count=100"};
    CHECK(t, built_as(ICASH_OP_ITEMS, &arg, "get-sale-items", sorted, 3));
    arg.offset = 200;
    arg.flags = ICASH_ARG_SORT_OFF;
    CHECK(t, built_as(ICASH_OP_ITEMS, &arg, "get-sale-items", unsorted, 3));
}

static void t_completed_page_sends_filters_and_winter_local_from(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, ses, "&OperationStatus=NORMAL", sell,
                           "&OperationCompleteDateFrom=2025-11-28%2022%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=100&count=100"};
    arg.from_utc = 1764360000;
    arg.offset = 100;
    CHECK(t, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts, 6));
}

static void t_completed_from_in_summer_time(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, ses, "&OperationStatus=NORMAL", sell,
                           "&OperationCompleteDateFrom=2025-07-01%2023%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=0&count=100"};
    arg.from_utc = 1751400000;
    CHECK(t, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts, 6));
}

static void t_completed_from_zero_uses_seven_days_without_the_key(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, ses, "&OperationStatus=NORMAL", sell,
                           "&OperationCompleteDateFrom=2025-11-28%2022%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=0&count=100"};
    CHECK(t, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts, 6));
}

static void t_completed_from_zero_uses_local_midnight_of_the_key(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, ses, "&OperationStatus=NORMAL", sell,
                           "&OperationCompleteDateFrom=2025-11-01%2000%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=0&count=100"};
    icashfx_config_default();
    icashfx_config_set("ICASH_RECEIPTS_FROM", "2025-11-01");
    CHECK(t, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts, 6));
}

static void t_deleted_page_filters_by_creation_time(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, ses, "&OperationStatus=DELETED", sell,
                           "&OperationCreateDateFrom=2025-12-04%2022%3A00%3A00",
                           "&sort=OperationID&order=ASC&offset=0&count=100"};
    arg.from_utc = ICASHFX_NOW - ICASH_DELETED_WINDOW_S;
    CHECK(t, built_as(ICASH_OP_DELETED, &arg, "operations-list", parts, 6));
    arg.from_utc = 0;
    CHECK(t, built_as(ICASH_OP_DELETED, &arg, "operations-list", parts, 6));
}

static void t_open_page_and_one_receipt(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *open[] = {head, ses, "&OperationStatus=POS_OPEN", sell, "&sort=OperationID&order=ASC&offset=300&count=100"};
    const char *receipt[] = {head, ses, "&OperationID=5021"};
    arg.offset = 300;
    arg.prev_id = 77;
    CHECK(t, built_as(ICASH_OP_OPEN, &arg, "operations-list", open, 5));
    arg = icashfx_arg();
    arg.id = 5021;
    CHECK(t, built_as(ICASH_OP_RECEIPT, &arg, "get-operation", receipt, 3));
}

static void t_add_sends_every_field_with_a_cyrillic_name(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *parts[] = {head, ses, "&SaleItemInventoryID=CLUB-3&SaleItemName=", mojito,
                           "&SaleItemCashRegisterName=", mojito,
                           "&SaleItemType=PRODUCT&SaleItemPrimaryMeasureUnitID=1&SaleItemTaxGroupID=2"
                           "&SaleItemSellPrice=6.50&SaleItemForbidSales=0&SaleItemSaleItemGroupID=9"};
    icashfx_catalog_open();
    arg.id = icashfx_request_add("Мохито", 650);
    arg.rev = 1;
    CHECK_EQ_U64(t, arg.id, 1);
    CHECK(t, built_as(ICASH_OP_ADD, &arg, "add-sale-item", parts, 7));
}

static icash_arg_t change_arg(uint8_t mask, int32_t price_cents, uint32_t group, uint8_t forbid, const char *name) {
    pos_request_change_t request;
    icash_arg_t arg = icashfx_arg();
    memset(&request, 0, sizeof request);
    request.key = icashfx_key_of(41);
    request.mask = mask;
    request.price_cents = price_cents;
    request.group = group;
    request.forbid = forbid;
    if (name != NULL) memcpy(request.name, name, strlen(name));
    arg.id = icashfx_request_change(&request);
    arg.rev = 1;
    return arg;
}

static void t_update_sends_the_name_twice_for_the_name_bit(ctest_t *t) {
    const char *parts[] = {head, ses, "&EditSaleItemID=41&SaleItemName=",
                           "%D0%9B%D0%B8%D0%BC%D0%BE%D0%BD%D0%B0%D0%B4%D0%B0%20%D0%93%D0%BE%D0%BB%D1%8F%D0%BC%D0%B0",
                           "&SaleItemCashRegisterName=",
                           "%D0%9B%D0%B8%D0%BC%D0%BE%D0%BD%D0%B0%D0%B4%D0%B0%20%D0%93%D0%BE%D0%BB%D1%8F%D0%BC%D0%B0"};
    icash_arg_t arg;
    icashfx_catalog_open();
    arg = change_arg(POS_FIELD_NAME, 0, 0, 0, "Лимонада Голяма");
    CHECK(t, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", parts, 6));
}

static void t_update_sends_price_group_and_sales_bits(ctest_t *t) {
    const char *price[] = {head, ses, "&EditSaleItemID=41&SaleItemSellPrice=7.20"};
    const char *group[] = {head, ses, "&EditSaleItemID=41&SaleItemSaleItemGroupID=12"};
    const char *retire[] = {head, ses, "&EditSaleItemID=41&SaleItemForbidSales=1"};
    icash_arg_t arg;
    icashfx_catalog_open();
    arg = change_arg(POS_FIELD_PRICE, 720, 0, 0, NULL);
    CHECK(t, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", price, 3));
    icashfx_change_done(arg.id, 1, 0);
    arg = change_arg(POS_FIELD_GROUP, 0, 12, 0, NULL);
    CHECK(t, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", group, 3));
    icashfx_change_done(arg.id, 1, 0);
    arg = change_arg(POS_FIELD_SALES, 0, 0, 1, NULL);
    CHECK(t, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", retire, 3));
}

static void t_a_restore_sends_forbid_zero(ctest_t *t) {
    const char *restore[] = {head, ses, "&EditSaleItemID=41&SaleItemForbidSales=0"};
    icash_arg_t arg;
    icashfx_catalog_open();
    arg = change_arg(POS_FIELD_SALES, 0, 0, 1, NULL);
    icashfx_change_done(arg.id, 1, 0);
    arg = change_arg(POS_FIELD_SALES, 0, 0, 0, NULL);
    CHECK(t, arg.id != 0);
    CHECK(t, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", restore, 3));
}

static void t_update_fields_keep_their_order_for_every_bit(ctest_t *t) {
    const char *parts[] = {head, ses, "&EditSaleItemID=41&SaleItemName=", mojito, "&SaleItemCashRegisterName=", mojito,
                           "&SaleItemSellPrice=0.05&SaleItemSaleItemGroupID=12&SaleItemForbidSales=1"};
    icash_arg_t arg;
    icashfx_catalog_open();
    arg = change_arg(POS_FIELDS_ALL, 5, 12, 1, "Мохито");
    CHECK(t, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", parts, 7));
}

static void t_nonce_is_the_tick_second_or_one_past_the_last(ctest_t *t) {
    club_request_t request;
    icash_arg_t arg = icashfx_arg();
    icashfx_session_open(&g_session);
    CHECK(t, icashfx_build(&g_session, ICASH_OP_OPEN, &arg, &request));
    CHECK_EQ_I64(t, g_session.last_nonce, ICASHFX_NOW);
    CHECK(t, icashfx_build(&g_session, ICASH_OP_OPEN, &arg, &request));
    CHECK_EQ_I64(t, g_session.last_nonce, ICASHFX_NOW + 1);
    CHECK(t, core_str_find(request.body, core_str_from_cstr("&nonce=1764964801&signature=E48E018F81E6F0F5912431BB83E8"
                                                            "03EE807D66F5579A111DA4A4B7ADAB57E2EE&")) != CORE_NPOS);
    g_session.last_nonce = ICASHFX_NOW + 40;
    CHECK(t, icashfx_build(&g_session, ICASH_OP_OPEN, &arg, &request));
    CHECK_EQ_I64(t, g_session.last_nonce, ICASHFX_NOW + 41);
}

static void t_bad_signature_bumps_the_next_nonce_by_an_hour(ctest_t *t) {
    club_request_t request;
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    CHECK(t, icashfx_build(&g_session, ICASH_OP_OPEN, &arg, &request));
    parsed = icashfx_parse(&g_session, ICASH_OP_OPEN, &arg, "{'status':0,'error_message':'Bad signature or nonce'}");
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_BAD_SIGNATURE);
    arg.now_utc = ICASHFX_NOW + 1;
    CHECK(t, icashfx_build(&g_session, ICASH_OP_OPEN, &arg, &request));
    CHECK_EQ_I64(t, g_session.last_nonce, ICASHFX_NOW + 3601);
    CHECK(t, core_str_find(request.body, core_str_from_cstr("&nonce=1764968401&signature=41635509238F43A8128583296A64"
                                                            "FAB272ABE374924E7F6DF49D34154E47F285&")) != CORE_NPOS);
}

static bool holds(const icash_session_t *session, const char *secret) {
    const char *bytes = (const char *)session;
    size_t len = strlen(secret), position;
    for (position = 0; position + len <= sizeof *session; position++) {
        if (memcmp(bytes + position, secret, len) == 0) return true;
    }
    return false;
}

static void t_no_secret_reaches_the_session(ctest_t *t) {
    club_request_t request;
    icash_arg_t arg = icashfx_arg();
    memset(&g_session, 0, sizeof g_session);
    CHECK(t, icashfx_build(&g_session, ICASH_OP_ITEMS, &arg, &request));
    CHECK(t, icashfx_build(&g_session, ICASH_OP_ITEMS, &arg, &request));
    CHECK(t, !holds(&g_session, "s3cret"));
    CHECK(t, !holds(&g_session, "k3y"));
    CHECK(t, !holds(&g_session, "4711"));
}

static const char *const allowed_methods[] = {
    "login",         "get-sale-items",   "operations-list",      "get-operation",
    "add-sale-item", "update-sale-item", "get-sale-item-groups", "add-sale-item-group",
};

typedef struct {
    uint32_t built;
    uint32_t group_adds;
    uint32_t group_updates;
    uint32_t group_lists;
} trap_counts_t;

static bool allowed_path(core_str_t path) {
    char full[64];
    size_t index;
    for (index = 0; index < sizeof allowed_methods / sizeof allowed_methods[0]; index++) {
        full[0] = 0;
        strncat(full, "/clientapi/v1/", sizeof full - 1u);
        strncat(full, allowed_methods[index], sizeof full - strlen(full) - 1u);
        if (icashfx_is(path, full)) return true;
    }
    return false;
}

static bool names_edit(core_str_t text) {
    return core_str_find(text, core_str_from_cstr("edit-")) != CORE_NPOS;
}

static bool request_names_edit(const club_request_t *request) {
    return names_edit(request->method) || names_edit(request->host) || names_edit(request->path) ||
           names_edit(request->content_type) || names_edit(request->authorization) || names_edit(request->body);
}

static bool next_field(core_str_t *rest, core_str_t *field) {
    core_str_t whole = *rest;
    if (whole.len == 0) return false;
    if (core_str_split_once(whole, core_str_from_cstr("&"), field, rest)) return true;
    *field = whole;
    rest->len = 0;
    return true;
}

static bool field_named(core_str_t field, const char *name) {
    return core_str_starts_with(field, core_str_from_cstr(name));
}

static bool update_fields_follow_ses(core_str_t body) {
    static const char *const after_ses[] = {"EditSaleItemGroupID=", "SaleItemGroupName=", "SaleItemGroupOrder="};
    core_str_t rest = body, field;
    size_t index;
    bool found = false;
    while (!found && next_field(&rest, &field)) found = field_named(field, "ses=");
    for (index = 0; found && index < 3; index++) found = next_field(&rest, &field) && field_named(field, after_ses[index]);
    return found && rest.len == 0;
}

static void open_trap_catalog(void) {
    pos_request_change_t change;
    icashfx_catalog_open();
    icashfx_list_category(9, "Напитки", 0, -3, 0);
    icashfx_list_category(12, "Кафе", 0, 4, 0);
    (void)icashfx_category_add("Шотове", 15, POS_CATEGORY_FIELDS_ALL);
    (void)icashfx_category_change(9, "Коктейли", 0, POS_CATEGORY_FIELD_NAME);
    (void)icashfx_request_add("Мохито", 650);
    memset(&change, 0, sizeof change);
    change.key = icashfx_key_of(52);
    change.mask = POS_FIELD_PRICE;
    change.price_cents = 280;
    (void)icashfx_request_change(&change);
}

static void session_in(uint8_t state) {
    icashfx_session_open(&g_session);
    if (state == 0) memset(&g_session, 0, sizeof g_session);
    if (state == 1) g_session.state = ICASH_SESSION_LOGIN_SENT;
    if (state == 3) g_session.ses_len = 0;
}

static bool trap_build_ok(uint16_t operation, const icash_arg_t *arg, uint8_t state, trap_counts_t *counts) {
    club_request_t request;
    bool login;
    session_in(state);
    if (!icashfx_build(&g_session, operation, arg, &request)) return true;
    counts->built++;
    if (!allowed_path(request.path) || request_names_edit(&request)) return false;
    login = icashfx_is(request.path, "/clientapi/v1/login");
    if (!login && operation == ICASH_OP_GROUPS) counts->group_lists++;
    if (!login && operation == ICASH_OP_GROUP_ADD) counts->group_adds++;
    if (login || operation != ICASH_OP_GROUP_UPDATE) return true;
    counts->group_updates++;
    return icashfx_is(request.path, "/clientapi/v1/add-sale-item-group") && update_fields_follow_ses(request.body);
}

static bool trap_op_ok(uint16_t operation, trap_counts_t *counts) {
    static const uint32_t groups[] = {0, 9, 12};
    icash_arg_t arg = icashfx_arg();
    uint32_t id, group;
    uint8_t state;
    for (id = 1; id <= 3; id++) {
        for (group = 0; group < 3; group++) {
            for (state = 0; state < 4; state++) {
                arg.id = id;
                arg.rev = 1;
                arg.group = groups[group];
                if (!trap_build_ok(operation, &arg, state, counts)) return false;
            }
        }
    }
    return true;
}

static void t_no_request_of_any_op_or_session_names_edit_sale_item_group(ctest_t *t) {
    trap_counts_t counts;
    uint32_t operation;
    memset(&counts, 0, sizeof counts);
    open_trap_catalog();
    for (operation = 0; operation <= 255; operation++) CHECK(t, trap_op_ok((uint16_t)operation, &counts));
    CHECK(t, counts.built > 0);
    CHECK_EQ_U64(t, counts.group_lists, 9);
    CHECK_EQ_U64(t, counts.group_adds, 1);
    CHECK_EQ_U64(t, counts.group_updates, 1);
}

CTEST_SUITE("icashwire_build",
            {"login_replaces_the_wanted_op_while_no_session_is_open", t_login_replaces_the_wanted_op_while_no_session_is_open},
            {"an_open_state_without_a_session_value_logs_in", t_an_open_state_without_a_session_value_logs_in},
            {"items_page_sorts_by_id_unless_sort_is_off", t_items_page_sorts_by_id_unless_sort_is_off},
            {"completed_page_sends_filters_and_winter_local_from", t_completed_page_sends_filters_and_winter_local_from},
            {"completed_from_in_summer_time", t_completed_from_in_summer_time},
            {"completed_from_zero_uses_seven_days_without_the_key", t_completed_from_zero_uses_seven_days_without_the_key},
            {"completed_from_zero_uses_local_midnight_of_the_key", t_completed_from_zero_uses_local_midnight_of_the_key},
            {"deleted_page_filters_by_creation_time", t_deleted_page_filters_by_creation_time},
            {"open_page_and_one_receipt", t_open_page_and_one_receipt},
            {"add_sends_every_field_with_a_cyrillic_name", t_add_sends_every_field_with_a_cyrillic_name},
            {"update_sends_the_name_twice_for_the_name_bit", t_update_sends_the_name_twice_for_the_name_bit},
            {"update_sends_price_group_and_sales_bits", t_update_sends_price_group_and_sales_bits},
            {"a_restore_sends_forbid_zero", t_a_restore_sends_forbid_zero},
            {"update_fields_keep_their_order_for_every_bit", t_update_fields_keep_their_order_for_every_bit},
            {"nonce_is_the_tick_second_or_one_past_the_last", t_nonce_is_the_tick_second_or_one_past_the_last},
            {"bad_signature_bumps_the_next_nonce_by_an_hour", t_bad_signature_bumps_the_next_nonce_by_an_hour},
            {"no_secret_reaches_the_session", t_no_secret_reaches_the_session},
            {"no_request_of_any_op_or_session_names_edit_sale_item_group",
             t_no_request_of_any_op_or_session_names_edit_sale_item_group})
