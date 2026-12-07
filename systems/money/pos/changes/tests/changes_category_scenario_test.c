#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static items_menu before;

static unsigned list_with_new(uint32_t group, const char *name) {
    unsigned count = bench_list_row(BENCH_COCKTAILS, 0, BENCH_ORDER_COCKTAILS, "Коктейли");
    count += bench_list_row(BENCH_HOT, BENCH_COCKTAILS, BENCH_ORDER_HOT, "Hot drinks");
    count += bench_list_row(BENCH_SOFT, BENCH_HOT, BENCH_ORDER_SOFT, "Безалкохолни");
    if (group != 0) count += bench_list_row(group, BENCH_SOFT, 0, name);
    return count + bench_complete(group != 0 ? group : BENCH_SOFT, group != 0 ? 4 : 3);
}

static unsigned add_product_into(uint32_t group, const char *name) {
    pos_request_add add = changes_bench_add(name, 450, group);
    add.tax_group = BENCH_TAX;
    add.unit = BENCH_UNIT;
    return bench_request_add(&add);
}

static void t_a_group_list_while_a_rename_waits_keeps_the_requested_name(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли напитки");
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, list_with_new(0, NULL), 3);
    CHECK(test, bench_category_named(BENCH_HOT, "Топли напитки"));
    CHECK_EQ_U64(test, bench_category(BENCH_HOT)->sync, ITEMS_SYNC_WAITING);
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, list_with_new(0, NULL), 1);
    CHECK(test, bench_category_named(BENCH_HOT, "Hot drinks"));
    CHECK_EQ_U64(test, bench_category(BENCH_HOT)->sync, ITEMS_SYNC_ON_POS);
}

static void t_an_applied_add_is_confirmed_by_the_next_list(ctest_t *test) {
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_category_add("Специални"), 1);
    CHECK_EQ_U64(test, bench_category_done(1, 1, BENCH_NEW_ID), 1);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->sync, ITEMS_SYNC_NONE);
    CHECK_EQ_U64(test, list_with_new(BENCH_NEW_ID, "Специални"), 1);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_I64(test, bench_category(BENCH_NEW_ID)->order, 0);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->sync, ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, list_with_new(BENCH_NEW_ID, "Специални"), 0);
    CHECK_EQ_U64(test, items_category_of_key(bench_menu(), 1), BENCH_NEW_ID);
}

static void t_a_lost_add_is_bound_by_name_and_not_made_twice(ctest_t *test) {
    CHECK(test, bench_open_listed());
    (void)bench_category_add("Специални");
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, list_with_new(BENCH_NEW_ID, "специални"), 3);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->kind, POS_CHANGE_UPDATE);
    CHECK(test, bench_category_named(BENCH_NEW_ID, "Специални"));
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(test, bench_menu()->n_groups, 4);
    CHECK_EQ_U64(test, list_with_new(BENCH_NEW_ID, "Специални"), 0);
}

static void t_a_rename_to_a_name_another_category_holds_is_refused_here(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "КОКТЕЙЛИ");
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_DUPLICATE_NAME);
    rename = bench_category_rename(BENCH_SOFT, "Сокове");
    (void)bench_category_change(&rename);
    rename = bench_category_rename(BENCH_HOT, "сокове");
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_SOFT);
    rename = bench_category_rename(BENCH_HOT, "Безалкохолни");
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(test, bench_menu()->categories.n_changes, 2);
}

static void t_a_product_added_into_a_waiting_category_is_pushed_after_it(ctest_t *test) {
    CHECK(test, bench_open_listed());
    (void)bench_category_add("Ядки");
    CHECK_EQ_U64(test, add_product_into(BENCH_FIRST_LOCAL, "Бадеми"), 2);
    CHECK_EQ_U64(test, bench_category_done(1, 1, BENCH_NEW_ID), 1);
    CHECK_EQ_U64(test, bench_change(5)->group, BENCH_NEW_ID);
    CHECK_EQ_U64(test, bench_change(5)->kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 60), 1);
    CHECK_EQ_U64(test, bench_view(5)->groups[0], BENCH_NEW_ID);
    CHECK_EQ_U64(test, bench_view(5)->sync, ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, list_with_new(BENCH_NEW_ID, "Ядки"), 1);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->on_sale, 1);
}

static void t_a_category_gone_from_the_list_ends_its_waiting_change(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_COCKTAILS, "Миксове");
    CHECK(test, bench_open_listed());
    (void)bench_category_change(&rename);
    CHECK_EQ_U64(test, bench_list_row(BENCH_HOT, 0, BENCH_ORDER_HOT, "Hot drinks"), 1);
    CHECK_EQ_U64(test, bench_group_of(0), BENCH_COCKTAILS);
    CHECK_EQ_U64(test, bench_category(BENCH_COCKTAILS)->sync, ITEMS_SYNC_NONE);
    CHECK(test, bench_category_named(BENCH_COCKTAILS, "Коктейли"));
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CATEGORY_GONE);
    CHECK_EQ_U64(test, bench_category_add("Коктейли"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_CHANGE_SET);
}

static void t_item_pages_no_longer_overwrite_names_from_the_list(ctest_t *test) {
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, changes_bench_put_group(BENCH_HOT, "Топли"), EVTEST_OK);
    CHECK_EQ_U64(test, changes_bench_outputs(), 0);
    CHECK(test, changes_bench_is(items_group_name(bench_menu(), BENCH_HOT), "Hot drinks"));
    CHECK_EQ_U64(test, bench_list_row(BENCH_HOT, BENCH_COCKTAILS, BENCH_ORDER_HOT, "Топли"), 1);
    CHECK_EQ_U64(test, changes_bench_put_group(BENCH_HOT, "Hot drinks"), EVTEST_OK);
    CHECK_EQ_U64(test, changes_bench_outputs(), 0);
    CHECK(test, changes_bench_is(items_group_name(bench_menu(), BENCH_HOT), "Топли"));
}

static void every_new_command(void) {
    static pos_request_category_change rename;
    static pos_request_category_change reorder;
    rename = bench_category_rename(BENCH_HOT, "Топли");
    reorder = bench_category_reorder(BENCH_HOT, 9);
    (void)bench_category_add("Ядки");
    (void)bench_category_add_ordered("Сирена", 3);
    (void)add_product_into(BENCH_FIRST_LOCAL, "Бадеми");
    (void)bench_category_change(&rename);
    (void)bench_category_change(&reorder);
    (void)bench_category_done(3, 1, 0);
    (void)bench_category_done(3, 2, 0);
    (void)bench_category_done(1, 1, BENCH_NEW_ID);
    (void)bench_category_refused(2, 1, "Server error");
    (void)bench_category_discard(BENCH_SECOND_LOCAL);
    (void)bench_category_change(&rename);
    (void)list_with_new(BENCH_NEW_ID, "Ядки");
    (void)bench_complete(BENCH_HOT, 2);
}

static void t_replaying_a_category_session_rebuilds_the_same_state(ctest_t *test) {
    CHECK(test, bench_open_listed());
    every_new_command();
    CHECK_EQ_U64(test, bench_menu()->n_groups, 4);
    CHECK_EQ_U64(test, bench_menu()->categories.n_changes, 0);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->flags, POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    CHECK_EQ_U64(test, bench_category(BENCH_SOFT)->flags, POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    memcpy(&before, bench_menu(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(changes_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_menu(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("changes_category_scenario",
            {"a_group_list_while_a_rename_waits_keeps_the_requested_name",
             t_a_group_list_while_a_rename_waits_keeps_the_requested_name},
            {"an_applied_add_is_confirmed_by_the_next_list", t_an_applied_add_is_confirmed_by_the_next_list},
            {"a_lost_add_is_bound_by_name_and_not_made_twice", t_a_lost_add_is_bound_by_name_and_not_made_twice},
            {"a_rename_to_a_name_another_category_holds_is_refused_here",
             t_a_rename_to_a_name_another_category_holds_is_refused_here},
            {"a_product_added_into_a_waiting_category_is_pushed_after_it",
             t_a_product_added_into_a_waiting_category_is_pushed_after_it},
            {"a_category_gone_from_the_list_ends_its_waiting_change", t_a_category_gone_from_the_list_ends_its_waiting_change},
            {"item_pages_no_longer_overwrite_names_from_the_list", t_item_pages_no_longer_overwrite_names_from_the_list},
            {"replaying_a_category_session_rebuilds_the_same_state", t_replaying_a_category_session_rebuilds_the_same_state})
