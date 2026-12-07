#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum { ITEM_KEY = 7, ITEM_POS_ID = 41 };

static const char lemonade[] =
    "%D0%9B%D0%B8%D0%BC%D0%BE%D0%BD%D0%B0%D0%B4%D0%B0%20%D0%93%D0%BE%D0%BB%D1%8F%D0%BC%D0%B0";

static bool built_as(uint16_t operation, const icash_arg *arg, const char *method_name, const char *const *parts) {
    return bench_built_as(operation, arg, method_name, bench_joined(parts));
}

static void t_a_login_go_sends_the_login(ctest_t *test) {
    bench_sent sent;
    icash_arg arg = icash_request_bench_arg();
    const char *parts[] = {fx_head, "&WareHouseID=4711&UserID=27", NULL};
    CHECK(test, icash_request_bench_open());
    CHECK(test, bench_built(ICASH_OP_LOGIN, &arg, &sent));
    CHECK(test, icash_request_bench_is(sent.path, "/clientapi/v1/login"));
    CHECK(test, icash_request_bench_is(sent.body, bench_joined(parts)));
    CHECK(test, sent.fixed.capture_bytes > 0);
    CHECK_EQ_U64(test, sent.fixed.to_blob, 0);
    CHECK_EQ_I64(test, bench_session()->last_nonce, BENCH_NOW);
}

static void t_items_page_sorts_by_id_unless_sort_is_off(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *sorted[] = {fx_head, fx_ses, "&sort=SaleItemID&order=ASC&offset=0&count=100", NULL};
    const char *unsorted[] = {fx_head, fx_ses, "&offset=200&count=100", NULL};
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_ITEMS, &arg, "get-sale-items", sorted));
    arg.offset = 200;
    arg.flags = ICASH_ARG_SORT_OFF;
    CHECK(test, built_as(ICASH_OP_ITEMS, &arg, "get-sale-items", unsorted));
}

static void t_completed_page_sends_filters_and_winter_local_from(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *parts[] = {fx_head, fx_ses, "&OperationStatus=NORMAL", fx_sell,
                           "&OperationCompleteDateFrom=2025-11-28%2022%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=100&count=100", NULL};
    arg.from_utc = 1764360000;
    arg.offset = 100;
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts));
}

static void t_completed_from_in_summer_time(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *parts[] = {fx_head, fx_ses, "&OperationStatus=NORMAL", fx_sell,
                           "&OperationCompleteDateFrom=2025-07-01%2023%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=0&count=100", NULL};
    arg.from_utc = 1751400000;
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts));
}

static void t_completed_from_zero_uses_seven_days_without_the_key(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *parts[] = {fx_head, fx_ses, "&OperationStatus=NORMAL", fx_sell,
                           "&OperationCompleteDateFrom=2025-11-28%2022%3A00%3A00",
                           "&sort=OperationCompleteDate&order=ASC&offset=0&count=100", NULL};
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts));
    arg.from_utc = -5;
    CHECK(test, built_as(ICASH_OP_COMPLETED, &arg, "operations-list", parts));
}

static void t_deleted_page_filters_by_creation_time(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *parts[] = {fx_head, fx_ses, "&OperationStatus=DELETED", fx_sell,
                           "&OperationCreateDateFrom=2025-12-04%2022%3A00%3A00",
                           "&sort=OperationID&order=ASC&offset=0&count=100", NULL};
    arg.from_utc = BENCH_NOW - ICASH_REQUEST_DELETED_WINDOW_S;
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_DELETED, &arg, "operations-list", parts));
    arg.from_utc = 0;
    CHECK(test, built_as(ICASH_OP_DELETED, &arg, "operations-list", parts));
}

static void t_open_page_and_one_receipt(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *open[] = {fx_head, fx_ses, "&OperationStatus=POS_OPEN", fx_sell,
                          "&sort=OperationID&order=ASC&offset=300&count=100", NULL};
    const char *receipt[] = {fx_head, fx_ses, "&OperationID=5021", NULL};
    arg.offset = 300;
    arg.prev_id = 77;
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_OPEN, &arg, "operations-list", open));
    arg = icash_request_bench_arg();
    arg.item_id = 5021;
    CHECK(test, built_as(ICASH_OP_RECEIPT, &arg, "get-operation", receipt));
}

static void t_add_sends_every_field_with_a_cyrillic_name(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *parts[] = {fx_head, fx_ses, "&SaleItemInventoryID=CLUB-3&SaleItemName=", fx_mojito,
                           "&SaleItemCashRegisterName=", fx_mojito,
                           "&SaleItemType=PRODUCT&SaleItemPrimaryMeasureUnitID=1&SaleItemTaxGroupID=2"
                           "&SaleItemSellPrice=6.50&SaleItemForbidSales=0&SaleItemSaleItemGroupID=9", NULL};
    CHECK(test, icash_request_bench_open());
    arg.item_id = fx_add(1, 3, "Мохито", 650);
    arg.rev = 1;
    CHECK_EQ_U64(test, arg.item_id, 1);
    CHECK(test, built_as(ICASH_OP_ADD, &arg, "add-sale-item", parts));
}

static icash_arg change_arg(uint32_t change, uint8_t mask, int32_t price_cents, const char *name) {
    pos_change_set base;
    icash_arg arg = icash_request_bench_arg();
    memset(&base, 0, sizeof base);
    base.mask = mask;
    base.price_cents = price_cents;
    arg.item_id = fx_update(change, ITEM_KEY, &base, name);
    arg.rev = 1;
    return arg;
}

static icash_arg change_with(uint32_t change, const pos_change_set *base, const char *name) {
    icash_arg arg = icash_request_bench_arg();
    arg.item_id = fx_update(change, ITEM_KEY, base, name);
    arg.rev = 1;
    return arg;
}

static void t_update_sends_the_name_twice_for_the_name_bit(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemName=", lemonade, "&SaleItemCashRegisterName=",
                           lemonade, NULL};
    icash_arg arg;
    CHECK(test, icash_request_bench_open() && fx_item(ITEM_KEY, ITEM_POS_ID));
    arg = change_arg(2, POS_FIELD_NAME, 0, "Лимонада Голяма");
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", parts));
}

static void t_update_sends_price_group_and_sales_bits(ctest_t *test) {
    const char *price[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemSellPrice=7.20", NULL};
    const char *group[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemSaleItemGroupID=12", NULL};
    const char *retire[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemForbidSales=1", NULL};
    pos_change_set base = {.mask = POS_FIELD_GROUP, .group = FX_COFFEE};
    pos_change_set sales = {.mask = POS_FIELD_SALES, .forbid = 1};
    icash_arg arg;
    CHECK(test, icash_request_bench_open() && fx_item(ITEM_KEY, ITEM_POS_ID));
    arg = change_arg(2, POS_FIELD_PRICE, 720, NULL);
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", price));
    CHECK(test, fx_change_done(arg.item_id, ITEM_KEY, ITEM_POS_ID));
    arg = change_with(3, &base, NULL);
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", group));
    CHECK(test, fx_change_done(arg.item_id, ITEM_KEY, ITEM_POS_ID));
    arg = change_with(4, &sales, NULL);
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", retire));
}

static void t_a_restore_sends_forbid_zero(ctest_t *test) {
    const char *restore[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemForbidSales=0", NULL};
    pos_change_set retire = {.mask = POS_FIELD_SALES, .forbid = 1};
    pos_change_set again = {.mask = POS_FIELD_SALES, .forbid = 0};
    icash_arg arg;
    CHECK(test, icash_request_bench_open() && fx_item(ITEM_KEY, ITEM_POS_ID));
    arg = change_with(2, &retire, NULL);
    CHECK(test, fx_change_done(arg.item_id, ITEM_KEY, ITEM_POS_ID));
    arg = change_with(3, &again, NULL);
    CHECK(test, arg.item_id != 0);
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", restore));
}

static void t_update_fields_keep_their_order_for_every_bit(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemName=", fx_mojito, "&SaleItemCashRegisterName=",
                           fx_mojito, "&SaleItemSellPrice=0.05&SaleItemSaleItemGroupID=12&SaleItemForbidSales=1", NULL};
    pos_change_set all = {.mask = POS_FIELDS_ALL, .price_cents = 5, .group = FX_COFFEE, .forbid = 1};
    icash_arg arg;
    CHECK(test, icash_request_bench_open() && fx_item(ITEM_KEY, ITEM_POS_ID));
    arg = change_with(2, &all, "Мохито");
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", parts));
}

static void t_a_negative_price_is_written_with_its_sign(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&EditSaleItemID=41&SaleItemSellPrice=-0.05", NULL};
    icash_arg arg;
    CHECK(test, icash_request_bench_open() && fx_item(ITEM_KEY, ITEM_POS_ID));
    arg = change_arg(2, POS_FIELD_PRICE, -5, NULL);
    CHECK(test, built_as(ICASH_OP_UPDATE, &arg, "update-sale-item", parts));
}

CTEST_SUITE("icash_request_build",
            {"a_login_go_sends_the_login", t_a_login_go_sends_the_login},
            {"items_page_sorts_by_id_unless_sort_is_off", t_items_page_sorts_by_id_unless_sort_is_off},
            {"completed_page_sends_filters_and_winter_local_from", t_completed_page_sends_filters_and_winter_local_from},
            {"completed_from_in_summer_time", t_completed_from_in_summer_time},
            {"completed_from_zero_uses_seven_days_without_the_key", t_completed_from_zero_uses_seven_days_without_the_key},
            {"deleted_page_filters_by_creation_time", t_deleted_page_filters_by_creation_time},
            {"open_page_and_one_receipt", t_open_page_and_one_receipt},
            {"add_sends_every_field_with_a_cyrillic_name", t_add_sends_every_field_with_a_cyrillic_name},
            {"update_sends_the_name_twice_for_the_name_bit", t_update_sends_the_name_twice_for_the_name_bit},
            {"update_sends_price_group_and_sales_bits", t_update_sends_price_group_and_sales_bits},
            {"a_restore_sends_forbid_zero", t_a_restore_sends_forbid_zero},
            {"update_fields_keep_their_order_for_every_bit", t_update_fields_keep_their_order_for_every_bit},
            {"a_negative_price_is_written_with_its_sign", t_a_negative_price_is_written_with_its_sign})
