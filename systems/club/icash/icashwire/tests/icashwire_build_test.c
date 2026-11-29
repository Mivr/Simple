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
            {"no_secret_reaches_the_session", t_no_secret_reaches_the_session})
