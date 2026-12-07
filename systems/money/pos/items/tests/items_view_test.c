#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static uint32_t keys[POS_ITEMS_CAP];
static items_menu empty;

static size_t list(uint32_t group, bool include_retired, const char *search) {
    items_query query = {.group = group, .include_retired = include_retired, .search = core_str_from_cstr(search)};
    return items_list(items_bench_menu(), &query, keys, POS_ITEMS_CAP);
}

static void pull_named(uint32_t pos_id, uint32_t prev_pos_id, uint32_t group, const char *name) {
    items_bench_pull(pos_id, prev_pos_id, 900, group);
    (void)items_bench_put_name(pos_id, name);
}

static bool retire_mojito(void) {
    pos_change_set retire = bench_change_fact(1, 4, POS_CHANGE_UPDATE, POS_FIELD_SALES);
    retire.forbid = 1;
    return bench_change_set_fact(&retire);
}

static void t_a_waiting_change_beats_the_pos_field_by_field(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    memcpy(items_bench_image(), items_bench_menu(), sizeof *items_bench_image());
    items_bench_image()->items[0].flags = (uint8_t)(items_bench_image()->items[0].flags | POS_FLAG_NAME_CUT | POS_FLAG_GROUPS_CUT);
    CHECK(test, items_bench_preset_image());
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_UPDATE, POS_FIELD_NAME | POS_FIELD_GROUP));
    CHECK(test, bench_change_named(1, "Джин"));
    items_view view = items_bench_view(1);
    CHECK(test, items_bench_is(view.name, "Джин"));
    CHECK_EQ_U64(test, view.groups[0], BENCH_SOFT);
    CHECK_EQ_U64(test, view.n_groups, 1);
    CHECK_EQ_I64(test, view.price_cents, 650);
    CHECK_EQ_U64(test, view.flags, POS_FLAG_PULLED);
    CHECK_EQ_U64(test, view.tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, view.sync, ITEMS_SYNC_WAITING);
    CHECK_EQ_U64(test, view.change, 1);
    CHECK_EQ_U64(test, view.pos_id, BENCH_GIN);
    CHECK(test, items_bench_is(view.inv, "BAR-17"));
    CHECK_EQ_U64(test, view.reason.len, 0);
}

static bool fail_both(void) {
    return bench_change_failed(1, 1, "Item is locked") && bench_change_failed(2, 1, "Name too long");
}

static void t_a_failed_update_is_not_overlaid_but_a_failed_add_is(ctest_t *test) {
    pos_change_set add = bench_change_fact(2, 5, POS_CHANGE_ADD, POS_FIELDS_ALL);
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_UPDATE, POS_FIELD_NAME));
    CHECK(test, bench_change_named(1, "Джин"));
    add.price_cents = 300;
    add.unit = BENCH_UNIT;
    CHECK(test, bench_change_set_fact(&add));
    CHECK(test, bench_change_named(2, "Боза"));
    CHECK(test, fail_both());
    CHECK(test, items_bench_is(items_bench_view(1).name, "Gin tonic"));
    items_view view = items_bench_view(5);
    CHECK(test, items_bench_is(view.name, "Боза"));
    CHECK_EQ_I64(test, view.price_cents, 300);
    CHECK_EQ_U64(test, view.unit, BENCH_UNIT);
    CHECK_EQ_U64(test, view.sync, ITEMS_SYNC_FAILED);
    CHECK(test, items_bench_is(view.reason, "Name too long"));
}

static uint8_t sale_of(uint32_t key) {
    return items_bench_view(key).sale;
}

static uint8_t sync_of(uint32_t key) {
    return items_bench_view(key).sync;
}

static void t_sale_and_sync_follow_status_gone_and_forbid(ctest_t *test) {
    static pos_put_item deleted;
    static pos_put_item retired;
    deleted = bench_item(BENCH_GIN, 0, 650, BENCH_COCKTAILS);
    retired = bench_item(BENCH_ESPRESSO, BENCH_GIN, 200, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    deleted.status = POS_STATUS_DELETED;
    retired.forbid = 1;
    CHECK_EQ_I64(test, bench_put_item(&deleted), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_item(&retired), EVTEST_OK);
    CHECK_EQ_I64(test, bench_pull_complete(BENCH_LEMONADE, 3), EVTEST_OK);
    CHECK_EQ_U64(test, sale_of(1), ITEMS_SALE_DELETED);
    CHECK_EQ_U64(test, sync_of(1), ITEMS_SYNC_NONE);
    CHECK_EQ_U64(test, sale_of(2), ITEMS_SALE_RETIRED);
    CHECK_EQ_U64(test, sync_of(2), ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, sale_of(3), ITEMS_SALE_ON);
    CHECK_EQ_U64(test, sale_of(4), ITEMS_SALE_GONE);
    CHECK_EQ_U64(test, sync_of(4), ITEMS_SYNC_NONE);
}

static void t_item_selectors_refuse_null_and_zero_inputs(ctest_t *test) {
    items_view view;
    CHECK(test, items_bench_open_menu());
    CHECK(test, !items_menu_read(NULL));
    CHECK_EQ_U64(test, items_key_of_pos_id(NULL, BENCH_GIN), 0);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), 0), 0);
    CHECK(test, !items_item_view(NULL, 1, &view));
    CHECK(test, !items_item_view(items_bench_menu(), 0, &view));
    CHECK(test, !items_item_view(items_bench_menu(), 1, NULL));
    CHECK(test, !items_item_view(items_bench_menu(), 99, &view));
    CHECK_EQ_U64(test, items_list(NULL, NULL, keys, 4), 0);
    CHECK_EQ_U64(test, items_list(items_bench_menu(), NULL, NULL, 4), 0);
    CHECK_EQ_U64(test, items_list(items_bench_menu(), NULL, keys, 0), 0);
    CHECK(test, !items_text_ok(NULL, 4));
}

static void check_group_refusals(ctest_t *test) {
    items_group_info info;
    CHECK_EQ_U64(test, items_group_name(NULL, BENCH_HOT).len, 0);
    CHECK_EQ_U64(test, items_group_name(items_bench_menu(), 0).len, 0);
    CHECK_EQ_U64(test, items_group_name(items_bench_menu(), 99).len, 0);
    CHECK_EQ_U64(test, items_group_by_name(NULL, core_str_from_cstr("Hot drinks")), 0);
    CHECK(test, !items_group_describe(NULL, BENCH_HOT, &info));
    CHECK(test, !items_group_describe(items_bench_menu(), 0, &info));
    CHECK(test, !items_group_describe(items_bench_menu(), BENCH_HOT, NULL));
    CHECK(test, !items_group_describe(items_bench_menu(), 99, &info));
    CHECK_EQ_U64(test, items_group_list(NULL, keys, 4), 0);
    CHECK_EQ_U64(test, items_group_list(items_bench_menu(), NULL, 4), 0);
    CHECK_EQ_U64(test, items_group_list(items_bench_menu(), keys, 0), 0);
}

static void check_change_refusals(ctest_t *test) {
    items_change_info change;
    uint32_t waiting = 9, failed = 9;
    CHECK(test, !items_change_of(NULL, 1, &change));
    CHECK(test, !items_change_of(items_bench_menu(), 0, &change));
    CHECK(test, !items_change_of(items_bench_menu(), 1, NULL));
    CHECK(test, !items_change_of(items_bench_menu(), 1, &change));
    CHECK(test, !items_change_get(NULL, 1, &change));
    CHECK(test, !items_change_get(items_bench_menu(), 0, &change));
    CHECK(test, !items_change_get(items_bench_menu(), 1, NULL));
    CHECK_EQ_U64(test, items_changes(NULL, keys, 4), 0);
    CHECK_EQ_U64(test, items_changes(items_bench_menu(), NULL, 4), 0);
    items_change_counts(NULL, &waiting, &failed);
    CHECK_EQ_U64(test, waiting + failed, 0);
    items_change_counts(items_bench_menu(), NULL, NULL);
}

static void t_group_and_change_selectors_refuse_null_and_zero_inputs(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    check_group_refusals(test);
    check_change_refusals(test);
}

static void t_menu_read_and_key_of_pos_id(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    CHECK(test, !items_menu_read(&empty));
    CHECK(test, items_menu_read(items_bench_menu()));
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), BENCH_LEMONADE), 3);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), 1000), 0);
    CHECK(test, items_bench_open());
    CHECK(test, bench_local_add(1, 1, "Боза"));
    CHECK(test, !items_menu_read(items_bench_menu()));
}

static void t_list_orders_by_group_name_then_name_then_key(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    pull_named(50, BENCH_MOJITO, 0, "Абсент");
    pull_named(51, 50, BENCH_COCKTAILS, "Gin tonic");
    CHECK_EQ_U64(test, list(0, false, ""), 6);
    CHECK_EQ_U64(test, keys[0], 2);
    CHECK_EQ_U64(test, keys[1], 3);
    CHECK_EQ_U64(test, keys[2], 1);
    CHECK_EQ_U64(test, keys[3], 6);
    CHECK_EQ_U64(test, keys[4], 4);
    CHECK_EQ_U64(test, keys[5], 5);
    CHECK_EQ_U64(test, items_list(items_bench_menu(), NULL, keys, 2), 2);
    CHECK_EQ_U64(test, keys[0], 2);
    CHECK_EQ_U64(test, keys[1], 3);
}

static void t_list_filters_by_group_search_and_sale(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    CHECK(test, retire_mojito());
    CHECK_EQ_U64(test, list(BENCH_COCKTAILS, false, ""), 1);
    CHECK_EQ_U64(test, keys[0], 1);
    CHECK_EQ_U64(test, list(BENCH_COCKTAILS, true, ""), 2);
    CHECK_EQ_U64(test, list(0, true, "МОХ"), 1);
    CHECK_EQ_U64(test, keys[0], 4);
    CHECK_EQ_U64(test, list(0, false, "TONIC"), 1);
    CHECK_EQ_U64(test, list(0, false, "лимон"), 1);
    CHECK_EQ_U64(test, list(0, false, "кафе"), 0);
    CHECK_EQ_U64(test, list(BENCH_HOT, false, "Gin"), 0);
    CHECK_EQ_U64(test, items_list(items_bench_menu(), NULL, keys, POS_ITEMS_CAP), 3);
}

static void t_case_folding_covers_ascii_and_cyrillic_capitals_only(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    pull_named(50, BENCH_MOJITO, BENCH_SOFT, "ЀЁЂЃЄЅІЇЈЉЊЋЌЍЎЏ АБВЯ");
    pull_named(51, 50, BENCH_SOFT, "Ψ Café");
    CHECK_EQ_U64(test, list(0, false, "ѐёђѓєѕіїјљњћќѝўџ абвя"), 1);
    CHECK_EQ_U64(test, keys[0], 5);
    CHECK_EQ_U64(test, list(0, false, "ψ"), 0);
    CHECK_EQ_U64(test, list(0, false, "CAFÉ"), 0);
    CHECK_EQ_U64(test, list(0, false, "CAFé"), 1);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("БЕЗАЛКОХОЛНИ")), BENCH_SOFT);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("hot DRINKS")), BENCH_HOT);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("Hot drink")), 0);
    CHECK(test, items_fold_equal(core_str_from_cstr("АБВ"), core_str_from_cstr("абв")));
}

static void t_group_by_name_takes_the_lowest_id(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_group(3, "hot drinks"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_group(11, "HOT DRINKS"), EVTEST_OK);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("Hot Drinks")), 3);
}

static void t_group_info_counts_sales_and_names_the_defaults(ctest_t *test) {
    items_group_info info;
    CHECK(test, items_bench_open_menu());
    CHECK(test, retire_mojito());
    CHECK(test, items_group_describe(items_bench_menu(), BENCH_COCKTAILS, &info));
    CHECK_EQ_U64(test, info.group, BENCH_COCKTAILS);
    CHECK(test, items_bench_is(info.name, "Коктейли"));
    CHECK_EQ_U64(test, info.on_sale, 1);
    CHECK_EQ_U64(test, info.retired, 1);
    CHECK_EQ_U64(test, info.tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, info.unit, BENCH_UNIT);
    CHECK_EQ_U64(test, info.flags, 0);
    CHECK_EQ_I64(test, bench_put_group(12, "Специалитети"), EVTEST_OK);
    CHECK(test, items_group_describe(items_bench_menu(), 12, &info));
    CHECK_EQ_U64(test, info.on_sale + info.retired + info.tax_group + info.unit, 0);
}

static void t_group_list_orders_by_name_then_id(ctest_t *test) {
    uint32_t groups[8];
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_group(2, "Hot drinks"), EVTEST_OK);
    CHECK_EQ_U64(test, items_group_list(items_bench_menu(), groups, 8), 4);
    CHECK_EQ_U64(test, groups[0], 2);
    CHECK_EQ_U64(test, groups[1], BENCH_HOT);
    CHECK_EQ_U64(test, groups[2], BENCH_SOFT);
    CHECK_EQ_U64(test, groups[3], BENCH_COCKTAILS);
    CHECK_EQ_U64(test, items_group_list(items_bench_menu(), groups, 1), 1);
    CHECK_EQ_U64(test, groups[0], 2);
}

static void t_change_selectors_describe_waiting_and_failed_changes(ctest_t *test) {
    pos_change_set reprice = bench_change_fact(1, 2, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    items_change_info info;
    uint32_t changes[4], waiting = 0, failed = 0;
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_change_set_fact(&reprice));
    CHECK(test, bench_local_add(2, 5, "Боза"));
    CHECK(test, bench_change_failed(1, 1, "Item is locked"));
    CHECK(test, items_change_get(items_bench_menu(), 2, &info));
    CHECK_EQ_U64(test, info.key, 5);
    CHECK_EQ_U64(test, info.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, info.pos_id, 0);
    CHECK(test, items_bench_is(info.name, "Боза"));
    CHECK(test, items_bench_is(info.inv, "CLUB-5"));
    CHECK_EQ_U64(test, info.tax_group, BENCH_TAX);
    CHECK(test, items_change_of(items_bench_menu(), 2, &info));
    CHECK_EQ_U64(test, info.state, POS_STATE_FAILED);
    CHECK_EQ_U64(test, info.pos_id, BENCH_ESPRESSO);
    CHECK_EQ_U64(test, info.name.len, 0);
    CHECK(test, items_bench_is(info.reason, "Item is locked"));
    CHECK_EQ_U64(test, items_changes(items_bench_menu(), changes, 4), 2);
    CHECK_EQ_U64(test, changes[0], 1);
    CHECK_EQ_U64(test, changes[1], 2);
    CHECK_EQ_U64(test, items_changes(items_bench_menu(), changes, 1), 1);
    items_change_counts(items_bench_menu(), &waiting, &failed);
    CHECK_EQ_U64(test, waiting, 1);
    CHECK_EQ_U64(test, failed, 1);
}

CTEST_SUITE("items_view",
    {"a_waiting_change_beats_the_pos_field_by_field", t_a_waiting_change_beats_the_pos_field_by_field},
    {"a_failed_update_is_not_overlaid_but_a_failed_add_is", t_a_failed_update_is_not_overlaid_but_a_failed_add_is},
    {"sale_and_sync_follow_status_gone_and_forbid", t_sale_and_sync_follow_status_gone_and_forbid},
    {"item_selectors_refuse_null_and_zero_inputs", t_item_selectors_refuse_null_and_zero_inputs},
    {"group_and_change_selectors_refuse_null_and_zero_inputs",
     t_group_and_change_selectors_refuse_null_and_zero_inputs},
    {"menu_read_and_key_of_pos_id", t_menu_read_and_key_of_pos_id},
    {"list_orders_by_group_name_then_name_then_key", t_list_orders_by_group_name_then_name_then_key},
    {"list_filters_by_group_search_and_sale", t_list_filters_by_group_search_and_sale},
    {"case_folding_covers_ascii_and_cyrillic_capitals_only", t_case_folding_covers_ascii_and_cyrillic_capitals_only},
    {"group_by_name_takes_the_lowest_id", t_group_by_name_takes_the_lowest_id},
    {"group_info_counts_sales_and_names_the_defaults", t_group_info_counts_sales_and_names_the_defaults},
    {"group_list_orders_by_name_then_id", t_group_list_orders_by_name_then_id},
    {"change_selectors_describe_waiting_and_failed_changes",
     t_change_selectors_describe_waiting_and_failed_changes})
