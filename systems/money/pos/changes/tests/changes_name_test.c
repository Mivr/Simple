#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static void check_refused(ctest_t *test, unsigned count, uint8_t reason, uint32_t group) {
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_REJECTED);
    CHECK_EQ_U64(test, bench_reason(0), reason);
    CHECK_EQ_U64(test, bench_rejected(0).other, group);
}

static unsigned raw_name(const pos_group *put) {
    return bench_raw(POS_PUT_CATEGORY_NAME, put, sizeof *put);
}

static void t_category_name_put_rejects_bad_commands_and_names(ctest_t *test) {
    pos_group put = {.group = BENCH_SNACKS, .flags = POS_FLAG_GONE};
    CHECK(test, bench_open_menu());
    check_refused(test, bench_put_category_name(0, "Нищо"), POS_REJECT_BAD_COMMAND, 0);
    check_refused(test, bench_put_category_name(BENCH_FIRST_LOCAL, "Нищо"), POS_REJECT_BAD_COMMAND, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_rejected(0).command, POS_COMMAND_PUT_CATEGORY_NAME);
    CHECK_EQ_U64(test, raw_name(&put), 1);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    put.flags = 0;
    put.reserved[2] = 1;
    CHECK_EQ_U64(test, raw_name(&put), 1);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    check_refused(test, bench_put_category_name(BENCH_SNACKS, "\xC0\x80"), POS_REJECT_BAD_NAME, BENCH_SNACKS);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, BENCH_SNACKS);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_SNACKS, ""), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_GROUP_SET);
}

static void t_category_name_put_sets_new_and_changed_names_only(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_SNACKS, "Ядки"), 1);
    CHECK_EQ_U64(test, bench_group_fact(0)->group, BENCH_SNACKS);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_SNACKS, "Ядки"), 0);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_COCKTAILS, "Коктейли"), 0);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_COCKTAILS, "Коктейли и шотове"), 1);
    CHECK(test, changes_bench_is(items_group_name(bench_menu(), BENCH_COCKTAILS), "Коктейли и шотове"));
    CHECK_EQ_U64(test, bench_menu()->n_groups, 4);
}

static void t_category_name_put_binds_a_waiting_add_case_insensitively(ctest_t *test) {
    pos_category_applied applied;
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_category_add("Специални"), 1);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_NEW_ID, "СПЕЦИАЛНИ"), 2);
    applied = *bench_category_applied_fact(0);
    CHECK_EQ_U64(test, applied.change, 1);
    CHECK_EQ_U64(test, applied.rev, 1);
    CHECK_EQ_U64(test, applied.group, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, applied.pos_group, BENCH_NEW_ID);
    CHECK_EQ_U64(test, applied.outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(test, bench_group_fact(1)->group, BENCH_NEW_ID);
    CHECK_EQ_U64(test, items_category_of_key(bench_menu(), 1), BENCH_NEW_ID);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->sync, ITEMS_SYNC_WAITING);
    CHECK(test, bench_category_named(BENCH_NEW_ID, "Специални"));
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->group, UINT32_MAX);
}

static void t_category_name_put_binds_a_failed_add(ctest_t *test) {
    CHECK(test, bench_open_menu());
    (void)bench_category_add("Специални");
    CHECK_EQ_U64(test, bench_category_refused(1, 1, "Server error"), 1);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->state, POS_STATE_FAILED);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_NEW_ID, "специални"), 2);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_APPLIED);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->state, POS_STATE_WAITING);
}

static void t_name_put_skips_bind_for_a_cut_name_known_id_or_other_name(ctest_t *test) {
    pos_group put = {.group = BENCH_NEW_ID, .flags = POS_FLAG_NAME_CUT};
    CHECK(test, bench_open_menu());
    (void)bench_category_add("Специални");
    changes_bench_copy(put.name, sizeof put.name, "Специални");
    CHECK_EQ_U64(test, bench_step(POS_PUT_CATEGORY_NAME, &put, sizeof put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_kind(0), POS_GROUP_SET);
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_COCKTAILS, "Специални"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_GROUP_SET);
    CHECK_EQ_U64(test, bench_put_category_name(41, "Специални вечери"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_GROUP_SET);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->flags, POS_CATEGORY_FLAG_LOCAL);
}

static void t_category_name_put_binds_the_lowest_key_of_equal_names(ctest_t *test) {
    pos_category_change_set first = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + 3u, .kind = POS_CHANGE_ADD,
                                     .mask = POS_CATEGORY_FIELD_NAME};
    pos_category_change_set second = {.change = 2, .rev = 1, .group = POS_GROUP_LOCAL + 2u, .kind = POS_CHANGE_ADD,
                                      .mask = POS_CATEGORY_FIELD_NAME};
    CHECK(test, bench_open_menu());
    changes_bench_copy(first.name, sizeof first.name, "Ядки");
    changes_bench_copy(second.name, sizeof second.name, "ЯДКИ");
    CHECK(test, changes_bench_fold(POS_CATEGORY_CHANGE_SET, &first, sizeof first));
    CHECK(test, changes_bench_fold(POS_CATEGORY_CHANGE_SET, &second, sizeof second));
    CHECK_EQ_U64(test, bench_put_category_name(BENCH_NEW_ID, "ядки"), 2);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->change, 2);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->group, POS_GROUP_LOCAL + 2u);
}

static void t_item_group_put_binds_and_is_ignored_once_listed(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, changes_bench_put_group(BENCH_HOT, "Топли напитки"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_kind(0), POS_GROUP_SET);
    CHECK(test, bench_list_menu());
    CHECK(test, changes_bench_is(items_group_name(bench_menu(), BENCH_HOT), "Hot drinks"));
    CHECK_EQ_U64(test, changes_bench_put_group(BENCH_HOT, "Топли напитки"), EVTEST_OK);
    CHECK_EQ_U64(test, changes_bench_outputs(), 0);
    CHECK(test, changes_bench_is(items_group_name(bench_menu(), BENCH_HOT), "Hot drinks"));
    (void)bench_category_add("Ядки");
    CHECK_EQ_U64(test, changes_bench_put_group(BENCH_SNACKS, "ЯДКИ"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_APPLIED);
    CHECK_EQ_U64(test, bench_kind(1), POS_GROUP_SET);
    CHECK_EQ_U64(test, items_category_of_key(bench_menu(), 1), BENCH_SNACKS);
}

static void t_item_and_group_puts_refuse_local_ids(ctest_t *test) {
    pos_put_item put = changes_bench_item(60, 60, 300, BENCH_FIRST_LOCAL);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, changes_bench_put_group(BENCH_FIRST_LOCAL, "Ядки"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, 0);
    CHECK_EQ_U64(test, changes_bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, 60);
}

CTEST_SUITE("changes_name",
            {"category_name_put_rejects_bad_commands_and_names", t_category_name_put_rejects_bad_commands_and_names},
            {"category_name_put_sets_new_and_changed_names_only", t_category_name_put_sets_new_and_changed_names_only},
            {"category_name_put_binds_a_waiting_add_case_insensitively",
             t_category_name_put_binds_a_waiting_add_case_insensitively},
            {"category_name_put_binds_a_failed_add", t_category_name_put_binds_a_failed_add},
            {"name_put_skips_bind_for_a_cut_name_known_id_or_other_name",
             t_name_put_skips_bind_for_a_cut_name_known_id_or_other_name},
            {"category_name_put_binds_the_lowest_key_of_equal_names", t_category_name_put_binds_the_lowest_key_of_equal_names},
            {"item_group_put_binds_and_is_ignored_once_listed", t_item_group_put_binds_and_is_ignored_once_listed},
            {"item_and_group_puts_refuse_local_ids", t_item_and_group_puts_refuse_local_ids})
