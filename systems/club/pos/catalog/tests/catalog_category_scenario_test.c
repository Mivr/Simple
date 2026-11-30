#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog, g_replayed;

static void listed(void) {
    memset(&g_replayed, 0, sizeof g_replayed);
    catfx_listed_menu(&g_catalog);
}

static unsigned list_with_new(uint32_t group, const char *name) {
    unsigned before = posfx_logged();
    (void)catfx_list_row(&g_catalog, POSFX_COCKTAILS, 0, CATFX_ORDER_COCKTAILS, "Коктейли");
    (void)catfx_list_row(&g_catalog, POSFX_HOT, POSFX_COCKTAILS, CATFX_ORDER_HOT, "Hot drinks");
    (void)catfx_list_row(&g_catalog, POSFX_SOFT, POSFX_HOT, CATFX_ORDER_SOFT, "Безалкохолни");
    if (group != 0) (void)catfx_list_row(&g_catalog, group, POSFX_SOFT, 0, name);
    (void)catfx_complete(&g_catalog, group != 0 ? group : POSFX_SOFT, group != 0 ? 4 : 3);
    return posfx_logged() - before;
}

static unsigned add_product_into(uint32_t group, const char *name) {
    pos_request_add_t add = posfx_add(name, 450, group);
    add.tax_group = POSFX_TAX;
    add.unit = POSFX_UNIT;
    return posfx_request_add(&g_catalog, &add);
}

static void t_a_group_list_while_a_rename_waits_keeps_the_requested_name(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли напитки");
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_log_reset();
    posfx_menu(&g_catalog);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 0);
    CHECK_EQ_U64(t, list_with_new(0, NULL), 3);
    CHECK(t, catfx_named(&g_catalog, POSFX_HOT, "Топли напитки"));
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_HOT), POS_SYNC_WAITING);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 1);
    CHECK(t, posfx_is(catfx_push(&g_catalog, 1).name, "Топли напитки"));
    CHECK_EQ_I64(t, catfx_push(&g_catalog, 1).order, CATFX_ORDER_HOT);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, list_with_new(0, NULL), 1);
    CHECK_EQ_U64(t, posfx_type(0), 0);
    CHECK(t, catfx_named(&g_catalog, POSFX_HOT, "Hot drinks"));
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_HOT), POS_SYNC_ON_POS);
}

static void t_an_applied_add_is_confirmed_by_the_next_list(ctest_t *t) {
    listed();
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Специални"), 1);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, CATFX_NEW_ID), 1);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_NEW_ID), POS_SYNC_NONE);
    CHECK_EQ_U64(t, list_with_new(CATFX_NEW_ID, "Специални"), 1);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, CATFX_NEW_ID), POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_I64(t, catfx_order(&g_catalog, CATFX_NEW_ID), 0);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_NEW_ID), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, list_with_new(CATFX_NEW_ID, "Специални"), 0);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), CATFX_NEW_ID);
}

static void t_a_lost_add_is_bound_by_name_and_not_made_twice(ctest_t *t) {
    pos_category_push_t push;
    listed();
    (void)catfx_add(&g_catalog, "Специални");
    CHECK_EQ_U64(t, catfx_push(&g_catalog, 1).kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, list_with_new(CATFX_NEW_ID, "специални"), 3);
    push = catfx_push(&g_catalog, 1);
    CHECK_EQ_U64(t, push.kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, push.group, CATFX_NEW_ID);
    CHECK(t, posfx_is(push.name, "Специални"));
    CHECK(t, push.pushable);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 1);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, catfx_applied_fact(0).outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(t, g_catalog.n_groups, 4);
    CHECK(t, catfx_named(&g_catalog, CATFX_NEW_ID, "Специални"));
    CHECK_EQ_U64(t, list_with_new(CATFX_NEW_ID, "Специални"), 0);
}

static void t_a_rename_to_a_name_another_category_holds_is_refused_here(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "КОКТЕЙЛИ");
    listed();
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_DUPLICATE_NAME);
    rename = catfx_rename(POSFX_SOFT, "Сокове");
    (void)catfx_change(&g_catalog, &rename);
    rename = catfx_rename(POSFX_HOT, "сокове");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, posfx_rejected(0).other, POSFX_SOFT);
    rename = catfx_rename(POSFX_HOT, "Безалкохолни");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 1);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 2);
}

static void t_a_product_added_into_a_waiting_category_is_pushed_after_it(ctest_t *t) {
    pos_change_info_t info;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    CHECK_EQ_U64(t, add_product_into(CATFX_FIRST_LOCAL, "Бадеми"), 2);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 0);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 1);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, CATFX_NEW_ID), 1);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 1);
    CHECK(t, pos_change_get(&g_catalog, 1, &info));
    CHECK_EQ_U64(t, info.group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, info.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 60), 1);
    CHECK_EQ_U64(t, posfx_view(&g_catalog, 5).groups[0], CATFX_NEW_ID);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 5), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, list_with_new(CATFX_NEW_ID, "Ядки"), 1);
    CHECK_EQ_U64(t, catfx_info(&g_catalog, CATFX_NEW_ID).on_sale, 1);
}

static void t_a_category_gone_from_the_list_ends_its_waiting_change(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_COCKTAILS, "Миксове");
    listed();
    (void)catfx_change(&g_catalog, &rename);
    CHECK_EQ_U64(t, catfx_list_row(&g_catalog, POSFX_HOT, 0, CATFX_ORDER_HOT, "Hot drinks"), 1);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_CATEGORY_GONE), POSFX_COCKTAILS);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_COCKTAILS), POS_SYNC_NONE);
    CHECK(t, catfx_named(&g_catalog, POSFX_COCKTAILS, "Коктейли"));
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 0);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_CATEGORY_GONE);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Коктейли"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_CHANGE_SET);
}

static void t_item_pages_no_longer_overwrite_names_from_the_list(ctest_t *t) {
    listed();
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POSFX_HOT, "Топли"), 0);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Hot drinks"));
    posfx_menu(&g_catalog);
    CHECK_EQ_U64(t, catfx_list_row(&g_catalog, POSFX_HOT, POSFX_COCKTAILS, CATFX_ORDER_HOT, "Топли"), 1);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POSFX_HOT, "Hot drinks"), 0);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Топли"));
}

static void run_every_new_command(void) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли");
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 9);
    (void)catfx_add(&g_catalog, "Ядки");
    (void)catfx_add_ordered(&g_catalog, "Сирена", 3);
    (void)add_product_into(CATFX_FIRST_LOCAL, "Бадеми");
    (void)catfx_change(&g_catalog, &rename);
    (void)catfx_change(&g_catalog, &reorder);
    (void)catfx_done(&g_catalog, 3, 1, 0);
    (void)catfx_done(&g_catalog, 3, 2, 0);
    (void)catfx_done(&g_catalog, 1, 1, CATFX_NEW_ID);
    (void)catfx_refused(&g_catalog, 2, 1, "Server error");
    (void)catfx_discard(&g_catalog, CATFX_SECOND_LOCAL);
    (void)catfx_change(&g_catalog, &rename);
    (void)list_with_new(CATFX_NEW_ID, "Ядки");
    (void)catfx_complete(&g_catalog, POSFX_HOT, 2);
}

static void t_replaying_a_category_session_rebuilds_the_same_slice(ctest_t *t) {
    listed();
    run_every_new_command();
    CHECK_EQ_U64(t, g_catalog.n_groups, 4);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, CATFX_NEW_ID), POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, POSFX_SOFT), POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    posfx_replay(&g_replayed);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_catalog, sizeof g_catalog);
}

CTEST_SUITE("catalog_category_scenario",
    {"a_group_list_while_a_rename_waits_keeps_the_requested_name",
     t_a_group_list_while_a_rename_waits_keeps_the_requested_name},
    {"an_applied_add_is_confirmed_by_the_next_list", t_an_applied_add_is_confirmed_by_the_next_list},
    {"a_lost_add_is_bound_by_name_and_not_made_twice",
     t_a_lost_add_is_bound_by_name_and_not_made_twice},
    {"a_rename_to_a_name_another_category_holds_is_refused_here",
     t_a_rename_to_a_name_another_category_holds_is_refused_here},
    {"a_product_added_into_a_waiting_category_is_pushed_after_it",
     t_a_product_added_into_a_waiting_category_is_pushed_after_it},
    {"a_category_gone_from_the_list_ends_its_waiting_change", t_a_category_gone_from_the_list_ends_its_waiting_change},
    {"item_pages_no_longer_overwrite_names_from_the_list", t_item_pages_no_longer_overwrite_names_from_the_list},
    {"replaying_a_category_session_rebuilds_the_same_slice",
     t_replaying_a_category_session_rebuilds_the_same_slice})
