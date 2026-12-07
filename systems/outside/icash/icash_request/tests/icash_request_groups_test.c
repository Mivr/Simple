#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum { LOCAL_SHOTS = 1, TONIC_KEY = 5 };

static const char shots[] = "%D0%A8%D0%BE%D1%82%D0%BE%D0%B2%D0%B5";
static const char cocktails[] = "%D0%9A%D0%BE%D0%BA%D1%82%D0%B5%D0%B9%D0%BB%D0%B8";
static const char coffee[] = "%D0%9A%D0%B0%D1%84%D0%B5";
static const char tonic[] = "%D0%A2%D0%BE%D0%BD%D0%B8%D0%BA";

static bool built_as(uint16_t operation, const icash_arg *arg, const char *method_name, const char *const *parts) {
    return bench_built_as(operation, arg, method_name, bench_joined(parts));
}

static bool refused(uint16_t operation, const icash_arg *arg) {
    return bench_session_open() && icash_request_bench_go(operation, arg) == EVTEST_OK && icash_request_bench_refused();
}

static bool open_listed(void) {
    return icash_request_bench_open() && fx_group(FX_DRINKS, "Напитки", -3, 0) && fx_group(FX_COFFEE, "Кафе", 4, 0);
}

static bool add_category(uint32_t change, const char *name, uint16_t order, uint8_t mask) {
    pos_category_change_set set = fx_category_of(change, POS_GROUP_LOCAL + LOCAL_SHOTS, order, mask);
    return fx_category(&set, POS_CHANGE_ADD, name);
}

static bool change_category(uint32_t change, uint32_t group, const char *name, uint16_t order) {
    uint8_t mask = name != NULL ? (uint8_t)POS_CATEGORY_FIELD_NAME : (uint8_t)POS_CATEGORY_FIELD_ORDER;
    pos_category_change_set set = fx_category_of(change, group, order, mask);
    return fx_category(&set, POS_CHANGE_UPDATE, name);
}

static void t_group_list_page_sorts_by_id_and_pages_by_offset(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    const char *first[] = {fx_head, fx_ses, "&sort=SaleItemGroupID&order=ASC&offset=0&count=100", NULL};
    const char *second[] = {fx_head, fx_ses, "&sort=SaleItemGroupID&order=ASC&offset=100&count=100", NULL};
    CHECK(test, icash_request_bench_open());
    CHECK(test, built_as(ICASH_OP_GROUPS, &arg, "get-sale-item-groups", first));
    arg.offset = 100;
    arg.prev_id = 77;
    arg.count = 100;
    arg.flags = ICASH_ARG_UNSORTED | ICASH_ARG_SORT_OFF;
    CHECK(test, built_as(ICASH_OP_GROUPS, &arg, "get-sale-item-groups", second));
}

static void t_group_add_without_an_order_sends_the_name_alone(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&SaleItemGroupName=", shots, NULL};
    icash_arg arg = fx_push_arg(1, 1, 0);
    CHECK(test, open_listed() && add_category(1, "Шотове", 0, POS_CATEGORY_FIELD_NAME));
    CHECK(test, built_as(ICASH_OP_GROUP_ADD, &arg, "add-sale-item-group", parts));
}

static void t_group_add_with_an_order_sends_it_after_the_name(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&SaleItemGroupName=", shots, "&SaleItemGroupOrder=15", NULL};
    icash_arg arg = fx_push_arg(1, 1, 0);
    CHECK(test, open_listed() && add_category(1, "Шотове", 15, POS_CATEGORY_FIELDS_ALL));
    CHECK(test, built_as(ICASH_OP_GROUP_ADD, &arg, "add-sale-item-group", parts));
}

static void t_a_rename_sends_the_id_the_name_and_the_negative_pos_order(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&EditSaleItemGroupID=9&SaleItemGroupName=", cocktails,
                           "&SaleItemGroupOrder=-3", NULL};
    icash_arg arg = fx_push_arg(2, 1, FX_DRINKS);
    CHECK(test, open_listed() && change_category(2, FX_DRINKS, "Коктейли", 0));
    CHECK(test, built_as(ICASH_OP_GROUP_UPDATE, &arg, "add-sale-item-group", parts));
}

static void t_a_new_order_alone_sends_the_mirrored_name_back(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&EditSaleItemGroupID=12&SaleItemGroupName=", coffee,
                           "&SaleItemGroupOrder=7", NULL};
    icash_arg arg = fx_push_arg(2, 1, FX_COFFEE);
    CHECK(test, open_listed() && change_category(2, FX_COFFEE, NULL, 7));
    CHECK(test, built_as(ICASH_OP_GROUP_UPDATE, &arg, "add-sale-item-group", parts));
}

static void t_a_merged_change_sends_every_requested_value_at_its_rev(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&EditSaleItemGroupID=12&SaleItemGroupName=", cocktails,
                           "&SaleItemGroupOrder=0", NULL};
    pos_category_change_set merged = fx_category_of(2, FX_COFFEE, 0, POS_CATEGORY_FIELDS_ALL);
    icash_arg arg = fx_push_arg(2, 1, FX_COFFEE);
    CHECK(test, open_listed() && change_category(2, FX_COFFEE, "Коктейли", 0));
    merged.rev = 2;
    CHECK(test, fx_category(&merged, POS_CHANGE_UPDATE, "Коктейли"));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &arg));
    arg.rev = 2;
    CHECK(test, built_as(ICASH_OP_GROUP_UPDATE, &arg, "add-sale-item-group", parts));
}

static void t_without_a_waiting_category_a_group_write_is_refused(ctest_t *test) {
    icash_arg arg = fx_push_arg(1, 1, 0);
    CHECK(test, icash_request_bench_open());
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &arg));
    arg.group = FX_DRINKS;
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_an_unknown_a_failed_or_a_stale_change_is_refused(ctest_t *test) {
    icash_arg arg = fx_push_arg(99, 1, 0);
    CHECK(test, open_listed());
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &arg));
    CHECK(test, add_category(1, "Шотове", 0, POS_CATEGORY_FIELD_NAME));
    arg = fx_push_arg(1, 2, 0);
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &arg));
    arg.rev = 1;
    CHECK(test, fx_category_failed(1, 1));
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &arg));
}

static void t_an_update_of_a_category_the_list_has_not_described_is_refused(ctest_t *test) {
    pos_group named = {.group = FX_DRINKS};
    icash_arg arg = fx_push_arg(2, 1, FX_DRINKS);
    memcpy(named.name, "Напитки", strlen("Напитки"));
    CHECK(test, icash_request_bench_open());
    CHECK(test, icash_request_bench_fold(OUTSIDE_FOREIGN_POS_GROUP_SET, &named, sizeof named) == EVTEST_OK);
    CHECK(test, change_category(2, FX_DRINKS, "Коктейли", 0));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &arg));
    CHECK(test, fx_group(FX_DRINKS, "Напитки", 2, 0));
    CHECK(test, !refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_an_update_of_a_category_that_gained_pos_settings_is_refused(ctest_t *test) {
    icash_arg arg = fx_push_arg(2, 1, FX_DRINKS);
    CHECK(test, open_listed() && change_category(2, FX_DRINKS, "Коктейли", 0));
    CHECK(test, fx_group(FX_DRINKS, "Напитки", -3, POS_CATEGORY_FLAG_EXTRAS));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_an_update_of_a_cut_name_without_a_new_name_is_refused(ctest_t *test) {
    icash_arg arg = fx_push_arg(2, 1, FX_COFFEE);
    CHECK(test, open_listed() && change_category(2, FX_COFFEE, NULL, 7));
    CHECK(test, fx_group_cut(FX_COFFEE, "Кафе", 4));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static bool two_categories(void) {
    return open_listed() && add_category(1, "Шотове", 0, POS_CATEGORY_FIELD_NAME) &&
           change_category(2, FX_DRINKS, "Коктейли", 0);
}

static void t_the_op_must_match_the_kind_and_the_group(ctest_t *test) {
    icash_arg add = fx_push_arg(1, 1, 0);
    icash_arg update = fx_push_arg(2, 1, FX_DRINKS);
    CHECK(test, two_categories());
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &add));
    add.group = FX_DRINKS;
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &add));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &add));
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &update));
    update.group = 0;
    CHECK(test, refused(ICASH_OP_GROUP_ADD, &update));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &update));
    update.group = FX_COFFEE;
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &update));
    update.group = FX_DRINKS;
    CHECK(test, !refused(ICASH_OP_GROUP_UPDATE, &update));
}

static void t_an_update_of_a_group_id_above_the_max_is_refused(ctest_t *test) {
    uint32_t above = (uint32_t)ICASH_REQUEST_GROUP_ID_MAX + 1u;
    icash_arg arg = fx_push_arg(2, 1, above);
    CHECK(test, icash_request_bench_open() && fx_group(above, "Напитки", 2, 0) && change_category(2, above, "Коктейли", 0));
    CHECK(test, refused(ICASH_OP_GROUP_UPDATE, &arg));
    arg = fx_push_arg(3, 1, FX_DRINKS);
    CHECK(test, fx_group(FX_DRINKS, "Кафе", 4, 0) && change_category(3, FX_DRINKS, "Коктейли", 0));
    CHECK(test, !refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_a_product_for_a_local_category_waits_for_the_category_id(ctest_t *test) {
    const char *parts[] = {fx_head, fx_ses, "&SaleItemInventoryID=CLUB-5&SaleItemName=", tonic,
                           "&SaleItemCashRegisterName=", tonic,
                           "&SaleItemType=PRODUCT&SaleItemPrimaryMeasureUnitID=1&SaleItemTaxGroupID=2"
                           "&SaleItemSellPrice=3.00&SaleItemForbidSales=0&SaleItemSaleItemGroupID=30", NULL};
    pos_change_named named = {.change = 3};
    icash_arg arg = fx_push_arg(3, 1, 0);
    memcpy(named.name, "Тоник", strlen("Тоник"));
    CHECK(test, open_listed() && add_category(1, "Шотове", 0, POS_CATEGORY_FIELD_NAME));
    CHECK(test, fx_add_in(3, TONIC_KEY, 300, POS_GROUP_LOCAL + LOCAL_SHOTS) == 3);
    CHECK(test, icash_request_bench_fold(OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &named, sizeof named) == EVTEST_OK);
    CHECK(test, refused(ICASH_OP_ADD, &arg));
    CHECK(test, fx_category_done(1, POS_GROUP_LOCAL + LOCAL_SHOTS, FX_NEW_GROUP));
    CHECK(test, built_as(ICASH_OP_ADD, &arg, "add-sale-item", parts));
}

static void t_a_product_moved_into_a_local_category_is_refused(ctest_t *test) {
    pos_change_set base = {.mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + LOCAL_SHOTS};
    icash_arg arg = fx_push_arg(2, 1, 0);
    CHECK(test, open_listed() && add_category(1, "Шотове", 0, POS_CATEGORY_FIELD_NAME));
    CHECK(test, fx_item(7, 41) && fx_update(2, 7, &base, NULL) == 2);
    CHECK(test, refused(ICASH_OP_UPDATE, &arg));
}

CTEST_SUITE("icash_request_groups",
            {"group_list_page_sorts_by_id_and_pages_by_offset", t_group_list_page_sorts_by_id_and_pages_by_offset},
            {"group_add_without_an_order_sends_the_name_alone", t_group_add_without_an_order_sends_the_name_alone},
            {"group_add_with_an_order_sends_it_after_the_name", t_group_add_with_an_order_sends_it_after_the_name},
            {"a_rename_sends_the_id_the_name_and_the_negative_pos_order",
             t_a_rename_sends_the_id_the_name_and_the_negative_pos_order},
            {"a_new_order_alone_sends_the_mirrored_name_back", t_a_new_order_alone_sends_the_mirrored_name_back},
            {"a_merged_change_sends_every_requested_value_at_its_rev",
             t_a_merged_change_sends_every_requested_value_at_its_rev},
            {"without_a_waiting_category_a_group_write_is_refused",
             t_without_a_waiting_category_a_group_write_is_refused},
            {"an_unknown_a_failed_or_a_stale_change_is_refused", t_an_unknown_a_failed_or_a_stale_change_is_refused},
            {"an_update_of_a_category_the_list_has_not_described_is_refused",
             t_an_update_of_a_category_the_list_has_not_described_is_refused},
            {"an_update_of_a_category_that_gained_pos_settings_is_refused",
             t_an_update_of_a_category_that_gained_pos_settings_is_refused},
            {"an_update_of_a_cut_name_without_a_new_name_is_refused",
             t_an_update_of_a_cut_name_without_a_new_name_is_refused},
            {"the_op_must_match_the_kind_and_the_group", t_the_op_must_match_the_kind_and_the_group},
            {"an_update_of_a_group_id_above_the_max_is_refused", t_an_update_of_a_group_id_above_the_max_is_refused},
            {"a_product_for_a_local_category_waits_for_the_category_id",
             t_a_product_for_a_local_category_waits_for_the_category_id},
            {"a_product_moved_into_a_local_category_is_refused", t_a_product_moved_into_a_local_category_is_refused})
