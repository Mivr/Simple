#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog;

static unsigned put_one(uint32_t pos_id, uint32_t group) {
    pos_put_item_t put = posfx_item(pos_id, pos_id, 100 + (int32_t)pos_id, group);
    return posfx_put_item(&g_catalog, &put);
}

static void fill_items(uint32_t count) {
    uint32_t pos_id;
    memset(&g_catalog, 0, sizeof g_catalog);
    (void)posfx_put_group(&g_catalog, POSFX_SOFT, "Безалкохолни");
    for (pos_id = 1; pos_id <= count; pos_id++) (void)put_one(pos_id, POSFX_SOFT);
}

static pos_key_t key_fact(unsigned index, uint16_t type) {
    pos_key_t fact = {0, 0};
    (void)ev_get(posfx_fact(index), pos_type(type), &fact, sizeof fact);
    return fact;
}

static void t_the_512th_item_fits_and_the_513th_is_items_full(ctest_t *t) {
    fill_items(POS_ITEMS_CAP - 1u);
    CHECK_EQ_U64(t, put_one(POS_ITEMS_CAP, POSFX_SOFT), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_ITEM_SET);
    CHECK_EQ_U64(t, g_catalog.n_items, POS_ITEMS_CAP);
    CHECK_EQ_U64(t, put_one(POS_ITEMS_CAP + 1u, POSFX_SOFT), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_ITEMS_FULL);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, POS_ITEMS_CAP + 1u);
    CHECK_EQ_U64(t, posfx_rejected(0).key, 0);
    CHECK_EQ_U64(t, put_one(7, POSFX_SOFT), 0);
}

static void t_a_full_catalog_evicts_the_gone_item_with_the_lowest_key(ctest_t *t) {
    fill_items(POS_ITEMS_CAP);
    (void)posfx_pull_complete(&g_catalog, POS_ITEMS_CAP - 3u, 1);
    CHECK_EQ_U64(t, put_one(POS_ITEMS_CAP + 1u, POSFX_SOFT), 2);
    CHECK_EQ_U64(t, posfx_type(0), POS_ITEM_DROPPED);
    CHECK_EQ_U64(t, key_fact(0, POS_ITEM_DROPPED).key, POS_ITEMS_CAP - 2u);
    CHECK_EQ_U64(t, posfx_type(1), POS_ITEM_SET);
    CHECK_EQ_U64(t, g_catalog.n_items, POS_ITEMS_CAP);
    CHECK_EQ_U64(t, posfx_key(&g_catalog, POS_ITEMS_CAP - 2u), 0);
    CHECK_EQ_U64(t, posfx_key(&g_catalog, POS_ITEMS_CAP + 1u), POS_ITEMS_CAP + 1u);
}

static void t_an_add_to_a_full_catalog_evicts_or_is_items_full(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    fill_items(POS_ITEMS_CAP);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_ITEMS_FULL);
    (void)posfx_pull_complete(&g_catalog, POS_ITEMS_CAP - 1u, 1);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 3);
    CHECK_EQ_U64(t, posfx_type(0), POS_ITEM_DROPPED);
    CHECK_EQ_U64(t, posfx_type(1), POS_CHANGE_SET);
    CHECK_EQ_U64(t, posfx_type(2), POS_CHANGE_NAMED);
    CHECK_EQ_U64(t, g_catalog.n_items, POS_ITEMS_CAP);
    CHECK(t, posfx_named(&g_catalog, POS_ITEMS_CAP + 1u, "Боза"));
}

static void t_a_full_key_counter_is_items_full(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    fill_items(3);
    g_catalog.next_key = UINT32_MAX;
    CHECK_EQ_U64(t, put_one(50, POSFX_SOFT), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_ITEMS_FULL);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_ITEMS_FULL);
}

static void fill_groups(uint32_t count, uint32_t unreferenced_a, uint32_t unreferenced_b) {
    uint32_t group;
    memset(&g_catalog, 0, sizeof g_catalog);
    for (group = 1; group <= count; group++) {
        (void)posfx_put_group(&g_catalog, group, "Група");
        if (group != unreferenced_a && group != unreferenced_b) (void)put_one(group, group);
    }
}

static void t_the_64th_group_fits_and_the_65th_is_groups_full(ctest_t *t) {
    fill_groups(POS_GROUPS_CAP - 1u, 0, 0);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POS_GROUPS_CAP, "Последна"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
    (void)put_one(POS_GROUPS_CAP, POS_GROUPS_CAP);
    CHECK_EQ_U64(t, g_catalog.n_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, 100, "Нова"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 100);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, 3, "Преименувана"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
}

static void t_a_full_group_table_evicts_the_lowest_unreferenced_group(ctest_t *t) {
    pos_request_change_t regroup = posfx_regroup(1, 10);
    pos_group_id_t dropped;
    fill_groups(POS_GROUPS_CAP, 10, 20);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &regroup), 1);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, 100, "Нова"), 2);
    CHECK(t, ev_get(posfx_fact(0), pos_type(POS_GROUP_DROPPED), &dropped, sizeof dropped));
    CHECK_EQ_U64(t, dropped.group, 20);
    CHECK_EQ_U64(t, posfx_type(1), POS_GROUP_SET);
    CHECK_EQ_U64(t, g_catalog.n_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(t, pos_group_name(&g_catalog, 20).len, 0);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, 100), "Нова"));
}

static void fill_changes(uint32_t items, uint32_t changes) {
    uint32_t key;
    fill_items(items);
    for (key = 1; key <= changes; key++) {
        pos_request_change_t reprice = posfx_reprice(key, 999);
        (void)posfx_request(&g_catalog, &reprice);
    }
}

static void t_the_256th_change_fits_and_the_257th_is_changes_full(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(POS_CHANGES_CAP, 999);
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    fill_changes(POS_CHANGES_CAP + 1u, POS_CHANGES_CAP - 1u);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CHANGE_SET);
    CHECK_EQ_U64(t, g_catalog.n_changes, POS_CHANGES_CAP);
    reprice.key = POS_CHANGES_CAP + 1u;
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 0);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_CHANGES_FULL);
    reprice = posfx_reprice(3, 1000);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CHANGE_SET);
}

static void t_a_full_change_counter_is_changes_full(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 999);
    fill_items(3);
    g_catalog.next_change = UINT32_MAX;
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_CHANGES_FULL);
}

CTEST_SUITE("catalog_capacity",
    {"the_512th_item_fits_and_the_513th_is_items_full", t_the_512th_item_fits_and_the_513th_is_items_full},
    {"a_full_catalog_evicts_the_gone_item_with_the_lowest_key",
     t_a_full_catalog_evicts_the_gone_item_with_the_lowest_key},
    {"an_add_to_a_full_catalog_evicts_or_is_items_full", t_an_add_to_a_full_catalog_evicts_or_is_items_full},
    {"a_full_key_counter_is_items_full", t_a_full_key_counter_is_items_full},
    {"the_64th_group_fits_and_the_65th_is_groups_full", t_the_64th_group_fits_and_the_65th_is_groups_full},
    {"a_full_group_table_evicts_the_lowest_unreferenced_group",
     t_a_full_group_table_evicts_the_lowest_unreferenced_group},
    {"the_256th_change_fits_and_the_257th_is_changes_full", t_the_256th_change_fits_and_the_257th_is_changes_full},
    {"a_full_change_counter_is_changes_full", t_a_full_change_counter_is_changes_full})
