#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog, g_empty;
static uint32_t g_keys[POS_ITEMS_CAP];

static void reset_menu(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    memset(&g_empty, 0, sizeof g_empty);
    memset(g_keys, 0, sizeof g_keys);
    posfx_menu(&g_catalog);
}

static size_t list(uint32_t group, bool include_retired, const char *search) {
    pos_query_t query;
    query.group = group;
    query.include_retired = include_retired;
    query.search = core_str_from_cstr(search);
    return pos_list(&g_catalog, &query, g_keys, POS_ITEMS_CAP);
}

static void t_a_waiting_change_beats_the_pos_field_by_field(ctest_t *t) {
    pos_request_change_t rename = posfx_rename(1, "Джин");
    pos_request_change_t regroup = posfx_regroup(1, POSFX_SOFT);
    pos_view_t view;
    reset_menu();
    g_catalog.items[0].flags = (uint8_t)(g_catalog.items[0].flags | POS_FLAG_NAME_CUT | POS_FLAG_GROUPS_CUT);
    (void)posfx_request(&g_catalog, &rename);
    (void)posfx_request(&g_catalog, &regroup);
    view = posfx_view(&g_catalog, 1);
    CHECK(t, posfx_is(view.name, "Джин"));
    CHECK_EQ_U64(t, view.groups[0], POSFX_SOFT);
    CHECK_EQ_U64(t, view.n_groups, 1);
    CHECK_EQ_I64(t, view.price_cents, 650);
    CHECK_EQ_U64(t, view.flags, POS_FLAG_PULLED);
    CHECK_EQ_U64(t, view.tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, view.sync, POS_SYNC_WAITING);
    CHECK_EQ_U64(t, view.change, 1);
    CHECK_EQ_U64(t, view.pos_id, POSFX_GIN);
    CHECK(t, posfx_is(view.inv, "BAR-17"));
    CHECK_EQ_U64(t, view.reason.len, 0);
}

static void t_a_failed_update_is_not_overlaid_but_a_failed_add_is(ctest_t *t) {
    pos_request_change_t rename = posfx_rename(1, "Джин");
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_view_t view;
    reset_menu();
    (void)posfx_request(&g_catalog, &rename);
    (void)posfx_request_add(&g_catalog, &add);
    (void)posfx_refused(&g_catalog, 1, 1, "Item is locked");
    (void)posfx_refused(&g_catalog, 2, 1, "Name too long");
    CHECK(t, posfx_named(&g_catalog, 1, "Gin tonic"));
    view = posfx_view(&g_catalog, 5);
    CHECK(t, posfx_is(view.name, "Боза"));
    CHECK_EQ_I64(t, view.price_cents, 300);
    CHECK_EQ_U64(t, view.unit, POSFX_UNIT);
    CHECK_EQ_U64(t, view.sync, POS_SYNC_FAILED);
    CHECK(t, posfx_is(view.reason, "Name too long"));
}

static void t_sale_and_sync_follow_status_gone_and_forbid(ctest_t *t) {
    pos_put_item_t deleted = posfx_item(POSFX_GIN, 0, 650, POSFX_COCKTAILS);
    pos_put_item_t retired = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT);
    reset_menu();
    deleted.status = POS_STATUS_DELETED;
    retired.forbid = 1;
    (void)posfx_put_item(&g_catalog, &deleted);
    (void)posfx_put_item(&g_catalog, &retired);
    (void)posfx_pull_complete(&g_catalog, POSFX_LEMONADE, 3);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 1), POS_SALE_DELETED);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 1), POS_SYNC_NONE);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 2), POS_SALE_RETIRED);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 2), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 3), POS_SALE_ON);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 4), POS_SALE_GONE);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 4), POS_SYNC_NONE);
}

static void t_item_selectors_refuse_null_and_zero_inputs(ctest_t *t) {
    pos_view_t view;
    reset_menu();
    CHECK(t, !pos_menu_read(NULL));
    CHECK_EQ_U64(t, pos_key_of_pos_id(NULL, POSFX_GIN), 0);
    CHECK_EQ_U64(t, pos_key_of_pos_id(&g_catalog, 0), 0);
    CHECK(t, !pos_view(NULL, 1, &view));
    CHECK(t, !pos_view(&g_catalog, 0, &view));
    CHECK(t, !pos_view(&g_catalog, 1, NULL));
    CHECK(t, !pos_view(&g_catalog, 99, &view));
    CHECK_EQ_U64(t, pos_list(NULL, NULL, g_keys, 4), 0);
    CHECK_EQ_U64(t, pos_list(&g_catalog, NULL, NULL, 4), 0);
    CHECK_EQ_U64(t, pos_list(&g_catalog, NULL, g_keys, 0), 0);
}

static void t_group_and_change_selectors_refuse_null_and_zero_inputs(ctest_t *t) {
    pos_group_info_t info;
    pos_change_info_t change;
    uint32_t waiting = 9, failed = 9;
    reset_menu();
    CHECK_EQ_U64(t, pos_group_name(NULL, POSFX_HOT).len, 0);
    CHECK_EQ_U64(t, pos_group_name(&g_catalog, 0).len, 0);
    CHECK_EQ_U64(t, pos_group_name(&g_catalog, 99).len, 0);
    CHECK_EQ_U64(t, pos_group_by_name(NULL, core_str_from_cstr("Hot drinks")), 0);
    CHECK(t, !pos_group_info(NULL, POSFX_HOT, &info));
    CHECK(t, !pos_group_info(&g_catalog, 0, &info));
    CHECK(t, !pos_group_info(&g_catalog, POSFX_HOT, NULL));
    CHECK(t, !pos_group_info(&g_catalog, 99, &info));
    CHECK_EQ_U64(t, pos_group_list(NULL, g_keys, 4), 0);
    CHECK_EQ_U64(t, pos_group_list(&g_catalog, NULL, 4), 0);
    CHECK_EQ_U64(t, pos_group_list(&g_catalog, g_keys, 0), 0);
    CHECK(t, !pos_change_of(NULL, 1, &change));
    CHECK(t, !pos_change_of(&g_catalog, 0, &change));
    CHECK(t, !pos_change_of(&g_catalog, 1, NULL));
    CHECK(t, !pos_change_of(&g_catalog, 1, &change));
    CHECK(t, !pos_change_get(NULL, 1, &change));
    CHECK(t, !pos_change_get(&g_catalog, 0, &change));
    CHECK(t, !pos_change_get(&g_catalog, 1, NULL));
    CHECK_EQ_U64(t, pos_next_waiting(NULL, 0), 0);
    CHECK_EQ_U64(t, pos_changes(NULL, g_keys, 4), 0);
    CHECK_EQ_U64(t, pos_changes(&g_catalog, NULL, 4), 0);
    pos_change_counts(NULL, &waiting, &failed);
    CHECK_EQ_U64(t, waiting + failed, 0);
    pos_change_counts(&g_catalog, NULL, NULL);
}

static void t_menu_read_and_key_of_pos_id(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    reset_menu();
    CHECK(t, !pos_menu_read(&g_empty));
    CHECK(t, pos_menu_read(&g_catalog));
    CHECK_EQ_U64(t, pos_key_of_pos_id(&g_catalog, POSFX_LEMONADE), 3);
    CHECK_EQ_U64(t, pos_key_of_pos_id(&g_catalog, 1000), 0);
    (void)posfx_request_add(&g_empty, &add);
    CHECK(t, !pos_menu_read(&g_empty));
}

static void t_list_orders_by_group_name_then_name_then_key(ctest_t *t) {
    reset_menu();
    posfx_pull(&g_catalog, 50, POSFX_MOJITO, 900, 0, "Абсент");
    posfx_pull(&g_catalog, 51, 50, 900, POSFX_COCKTAILS, "Gin tonic");
    CHECK_EQ_U64(t, list(0, false, ""), 6);
    CHECK_EQ_U64(t, g_keys[0], 2);
    CHECK_EQ_U64(t, g_keys[1], 3);
    CHECK_EQ_U64(t, g_keys[2], 1);
    CHECK_EQ_U64(t, g_keys[3], 6);
    CHECK_EQ_U64(t, g_keys[4], 4);
    CHECK_EQ_U64(t, g_keys[5], 5);
    CHECK_EQ_U64(t, pos_list(&g_catalog, NULL, g_keys, 2), 2);
    CHECK_EQ_U64(t, g_keys[0], 2);
    CHECK_EQ_U64(t, g_keys[1], 3);
}

static void t_list_filters_by_group_search_and_sale(ctest_t *t) {
    pos_request_change_t retire = posfx_sales(4, 1);
    reset_menu();
    (void)posfx_request(&g_catalog, &retire);
    CHECK_EQ_U64(t, list(POSFX_COCKTAILS, false, ""), 1);
    CHECK_EQ_U64(t, g_keys[0], 1);
    CHECK_EQ_U64(t, list(POSFX_COCKTAILS, true, ""), 2);
    CHECK_EQ_U64(t, list(0, true, "МОХ"), 1);
    CHECK_EQ_U64(t, g_keys[0], 4);
    CHECK_EQ_U64(t, list(0, false, "TONIC"), 1);
    CHECK_EQ_U64(t, list(0, false, "лимон"), 1);
    CHECK_EQ_U64(t, list(0, false, "кафе"), 0);
    CHECK_EQ_U64(t, list(POSFX_HOT, false, "Gin"), 0);
    CHECK_EQ_U64(t, pos_list(&g_catalog, NULL, g_keys, POS_ITEMS_CAP), 3);
}

static void t_case_folding_covers_ascii_and_cyrillic_capitals_only(ctest_t *t) {
    reset_menu();
    posfx_pull(&g_catalog, 50, POSFX_MOJITO, 100, POSFX_SOFT, "ЀЁЂЃЄЅІЇЈЉЊЋЌЍЎЏ АБВЯ");
    posfx_pull(&g_catalog, 51, 50, 100, POSFX_SOFT, "Ψ Café");
    CHECK_EQ_U64(t, list(0, false, "ѐёђѓєѕіїјљњћќѝўџ абвя"), 1);
    CHECK_EQ_U64(t, g_keys[0], 5);
    CHECK_EQ_U64(t, list(0, false, "ψ"), 0);
    CHECK_EQ_U64(t, list(0, false, "CAFÉ"), 0);
    CHECK_EQ_U64(t, list(0, false, "CAFé"), 1);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("БЕЗАЛКОХОЛНИ")), POSFX_SOFT);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("hot DRINKS")), POSFX_HOT);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("Hot drink")), 0);
}

static void t_group_by_name_takes_the_lowest_id(ctest_t *t) {
    reset_menu();
    (void)posfx_put_group(&g_catalog, 3, "hot drinks");
    (void)posfx_put_group(&g_catalog, 11, "HOT DRINKS");
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("Hot Drinks")), 3);
}

static void t_group_info_counts_sales_and_names_the_defaults(ctest_t *t) {
    pos_request_change_t retire = posfx_sales(4, 1);
    pos_group_info_t info;
    reset_menu();
    (void)posfx_request(&g_catalog, &retire);
    CHECK(t, pos_group_info(&g_catalog, POSFX_COCKTAILS, &info));
    CHECK_EQ_U64(t, info.group, POSFX_COCKTAILS);
    CHECK(t, posfx_is(info.name, "Коктейли"));
    CHECK_EQ_U64(t, info.on_sale, 1);
    CHECK_EQ_U64(t, info.retired, 1);
    CHECK_EQ_U64(t, info.tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, info.unit, POSFX_UNIT);
    CHECK_EQ_U64(t, info.flags, 0);
    (void)posfx_put_group(&g_catalog, 12, "Специалитети");
    CHECK(t, pos_group_info(&g_catalog, 12, &info));
    CHECK_EQ_U64(t, info.on_sale + info.retired + info.tax_group + info.unit, 0);
}

static void t_group_list_orders_by_name_then_id(ctest_t *t) {
    uint32_t groups[8];
    reset_menu();
    (void)posfx_put_group(&g_catalog, 2, "Hot drinks");
    CHECK_EQ_U64(t, pos_group_list(&g_catalog, groups, 8), 4);
    CHECK_EQ_U64(t, groups[0], 2);
    CHECK_EQ_U64(t, groups[1], POSFX_HOT);
    CHECK_EQ_U64(t, groups[2], POSFX_SOFT);
    CHECK_EQ_U64(t, groups[3], POSFX_COCKTAILS);
    CHECK_EQ_U64(t, pos_group_list(&g_catalog, groups, 1), 1);
    CHECK_EQ_U64(t, groups[0], 2);
}

static void t_change_selectors_describe_waiting_and_failed_changes(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_change_info_t info;
    uint32_t changes[4], waiting = 0, failed = 0;
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    (void)posfx_request_add(&g_catalog, &add);
    (void)posfx_refused(&g_catalog, 1, 1, "Item is locked");
    CHECK(t, pos_change_get(&g_catalog, 2, &info));
    CHECK_EQ_U64(t, info.key, 5);
    CHECK_EQ_U64(t, info.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, info.pos_id, 0);
    CHECK(t, posfx_is(info.name, "Боза"));
    CHECK(t, posfx_is(info.inv, "CLUB-5"));
    CHECK_EQ_U64(t, info.tax_group, POSFX_TAX);
    CHECK(t, pos_change_of(&g_catalog, 2, &info));
    CHECK_EQ_U64(t, info.state, POS_STATE_FAILED);
    CHECK_EQ_U64(t, info.pos_id, POSFX_ESPRESSO);
    CHECK_EQ_U64(t, info.name.len, 0);
    CHECK(t, posfx_is(info.reason, "Item is locked"));
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 2);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 2), 0);
    CHECK_EQ_U64(t, pos_changes(&g_catalog, changes, 4), 2);
    CHECK_EQ_U64(t, changes[0], 1);
    CHECK_EQ_U64(t, changes[1], 2);
    CHECK_EQ_U64(t, pos_changes(&g_catalog, changes, 1), 1);
    pos_change_counts(&g_catalog, &waiting, &failed);
    CHECK_EQ_U64(t, waiting, 1);
    CHECK_EQ_U64(t, failed, 1);
}

CTEST_SUITE("catalog_view",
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
