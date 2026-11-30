#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog;

static void put_item_in(uint32_t group) {
    pos_put_item_t put = posfx_item(group, group, 100, group);
    (void)posfx_put_item(&g_catalog, &put);
}

static void fill_groups(uint32_t count, uint32_t unreferenced_a, uint32_t unreferenced_b) {
    uint32_t group;
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_log_reset();
    for (group = 1; group <= count; group++) {
        (void)posfx_put_group(&g_catalog, group, "Група");
        if (group != unreferenced_a && group != unreferenced_b) put_item_in(group);
    }
}

static void mark_gone(uint32_t group) {
    pos_group_id_t gone = {group, 0};
    ev_t fact = posfx_ev(POS_CATEGORY_GONE, &gone, sizeof gone);
    pos_fold(&g_catalog, &fact);
}

static uint8_t add_refusal(const char *name) {
    if (catfx_add(&g_catalog, name) != 1 || posfx_type(0) != POS_REJECTED) return 0;
    return posfx_reason(0);
}

static void t_the_64th_slot_fits_an_add_and_the_65th_is_groups_full(ctest_t *t) {
    fill_groups(POS_GROUPS_CAP - 1u, 0, 0);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(t, g_catalog.n_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(t, add_refusal("Сирена"), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, 100, "Нова"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 100);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, 100);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, 3, "Преименувана"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
}

static void t_an_add_evicts_a_gone_category_before_an_unreferenced_one(ctest_t *t) {
    fill_groups(POS_GROUPS_CAP, 20, 30);
    mark_gone(30);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_GROUP_DROPPED), 30);
    CHECK_EQ_U64(t, posfx_type(1), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Сирена"), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_GROUP_DROPPED), 20);
    CHECK_EQ_U64(t, add_refusal("Маслини"), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(t, g_catalog.n_groups, POS_GROUPS_CAP);
}

static void t_a_gone_category_that_an_item_names_is_not_evicted(ctest_t *t) {
    fill_groups(POS_GROUPS_CAP, 20, 0);
    mark_gone(30);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_GROUP_DROPPED), 20);
}

static void t_eviction_never_takes_a_local_category_or_one_with_a_change(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(20, "Сирена");
    fill_groups(POS_GROUPS_CAP - 1u, 20, 30);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 1);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, 100, "Нова"), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_GROUP_DROPPED), 30);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, 101, "Друга"), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_GROUP_DROPPED), 100);
    put_item_in(101);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, 102, "Трета"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_GROUPS_FULL);
    CHECK(t, catfx_named(&g_catalog, 20, "Сирена"));
    CHECK(t, catfx_named(&g_catalog, CATFX_FIRST_LOCAL, "Ядки"));
}

static void t_the_put_group_of_items_evicts_by_the_same_rule(ctest_t *t) {
    fill_groups(POS_GROUPS_CAP, 20, 30);
    mark_gone(30);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, 100, "Нова"), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_GROUP_DROPPED), 30);
    CHECK_EQ_U64(t, pos_category(&g_catalog, 30, &(pos_category_info_t){0}), false);
}

static void t_the_key_counter_at_its_maximum_is_groups_full(ctest_t *t) {
    catfx_listed_menu(&g_catalog);
    g_catalog.categories.next_key = 0x7FFFFFFFu;
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 1);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).group, UINT32_MAX);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 0x7FFFFFFFu), UINT32_MAX);
    CHECK_EQ_U64(t, g_catalog.categories.next_key, 0x80000000u);
    CHECK_EQ_U64(t, add_refusal("Сирена"), POS_REJECT_GROUPS_FULL);
}

static void t_the_change_counter_at_its_maximum_refuses_new_changes_only(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 9);
    catfx_listed_menu(&g_catalog);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &reorder), 1);
    g_catalog.categories.next_change = UINT32_MAX;
    CHECK_EQ_U64(t, add_refusal("Ядки"), POS_REJECT_GROUPS_FULL);
    reorder = catfx_reorder(POSFX_HOT, 10);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &reorder), 1);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).rev, 2);
    reorder = catfx_reorder(POSFX_SOFT, 10);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &reorder), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_CHANGES_FULL);
}

CTEST_SUITE("catalog_category_capacity",
    {"the_64th_slot_fits_an_add_and_the_65th_is_groups_full", t_the_64th_slot_fits_an_add_and_the_65th_is_groups_full},
    {"an_add_evicts_a_gone_category_before_an_unreferenced_one",
     t_an_add_evicts_a_gone_category_before_an_unreferenced_one},
    {"a_gone_category_that_an_item_names_is_not_evicted", t_a_gone_category_that_an_item_names_is_not_evicted},
    {"eviction_never_takes_a_local_category_or_one_with_a_change",
     t_eviction_never_takes_a_local_category_or_one_with_a_change},
    {"the_put_group_of_items_evicts_by_the_same_rule", t_the_put_group_of_items_evicts_by_the_same_rule},
    {"the_key_counter_at_its_maximum_is_groups_full", t_the_key_counter_at_its_maximum_is_groups_full},
    {"the_change_counter_at_its_maximum_refuses_new_changes_only",
     t_the_change_counter_at_its_maximum_refuses_new_changes_only})
