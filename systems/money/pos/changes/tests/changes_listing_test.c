#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static void check_bad_put(ctest_t *test, const pos_put_category *put) {
    CHECK_EQ_U64(test, changes_bench_put_category(put), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_REJECTED);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_rejected(0).other, put->group);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, put->group);
}

static void t_category_put_rejects_bad_commands(ctest_t *test) {
    pos_put_category put = bench_listing(0, 0, 3);
    CHECK(test, bench_open_menu());
    check_bad_put(test, &put);
    put.group = BENCH_FIRST_LOCAL;
    check_bad_put(test, &put);
    put = bench_listing(BENCH_HOT, BENCH_FIRST_LOCAL, 3);
    check_bad_put(test, &put);
    put = bench_listing(BENCH_HOT, BENCH_COCKTAILS, 3);
    put.stand = BENCH_FIRST_LOCAL;
    check_bad_put(test, &put);
    put.stand = 0;
    put.flags = POS_CATEGORY_FLAG_LISTED;
    check_bad_put(test, &put);
    changes_bench_copy(put.stand_name, sizeof put.stand_name, "Бар");
    put.flags = 0;
    check_bad_put(test, &put);
    put.stand = BENCH_STAND;
    put.stand_name[5] = 0;
    put.stand_name[6] = 'x';
    check_bad_put(test, &put);
}

static void t_category_put_with_a_reserved_byte_is_bad_command(ctest_t *test) {
    pos_put_category put = bench_listing(BENCH_HOT, BENCH_COCKTAILS, 3);
    put.reserved[1] = 1;
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_raw(POS_PUT_CATEGORY, &put, sizeof put), 1);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_raw_rejected(0).pos_id, BENCH_HOT);
}

static void t_put_of_an_unknown_group_is_refused_after_its_gone_facts(ctest_t *test) {
    pos_put_category put = bench_listing(8, BENCH_COCKTAILS, 3);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 2);
    CHECK_EQ_U64(test, bench_group_of(0), BENCH_HOT);
    CHECK_EQ_U64(test, bench_reason(1), POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(test, bench_rejected(1).other, 8);
    CHECK_EQ_U64(test, bench_rejected(1).pos_id, 8);
}

static void t_category_put_lists_once_and_then_yields_nothing(ctest_t *test) {
    pos_put_category put = bench_listing(BENCH_COCKTAILS, 0, BENCH_ORDER_COCKTAILS);
    unsigned flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT;
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_list_count(), 3);
    CHECK_EQ_I64(test, bench_category(BENCH_SOFT)->order, BENCH_ORDER_SOFT);
    CHECK(test, bench_category(BENCH_SOFT)->order_known);
    CHECK_EQ_U64(test, bench_list_count(), 0);
    put.order = -2;
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 1);
    CHECK_EQ_I64(test, bench_listing_fact(0)->order, -2);
    put.stand = BENCH_STAND;
    put.flags = (uint8_t)flags;
    changes_bench_copy(put.stand_name, sizeof put.stand_name, "Бар 1");
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 1);
    CHECK_EQ_U64(test, bench_listing_fact(0)->flags, flags);
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 0);
    put.stand_name[0] = 'b';
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 1);
}

static void name_groups(uint32_t first, uint32_t last) {
    for (uint32_t group = first; group <= last; group++) (void)bench_put_category_name(group, "Група");
}

static void t_a_gap_in_the_list_marks_at_most_six_categories_gone(ctest_t *test) {
    pos_put_category put = bench_listing(10, 1, 0);
    CHECK(test, changes_bench_open());
    name_groups(1, 10);
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 7);
    for (unsigned index = 0; index < 6; index++) CHECK_EQ_U64(test, bench_group_of(index), 2 + index);
    CHECK_EQ_U64(test, bench_kind(6), POS_CATEGORY_SET);
    CHECK_EQ_U64(test, bench_category(7)->flags, POS_CATEGORY_FLAG_GONE);
    CHECK_EQ_U64(test, bench_category(8)->flags, 0);
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 2);
    CHECK_EQ_U64(test, bench_group_of(1), 9);
}

static void t_a_previous_id_at_or_above_the_put_marks_nothing(ctest_t *test) {
    pos_put_category put = bench_listing(3, 9, 0);
    CHECK(test, changes_bench_open());
    name_groups(1, 10);
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_SET);
    put = bench_listing(4, 4, 0);
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_SET);
}

static void t_complete_marks_at_most_eight_above_the_last_never_a_local(ctest_t *test) {
    CHECK(test, changes_bench_open());
    name_groups(1, 10);
    (void)bench_category_add("Ядки");
    CHECK_EQ_U64(test, bench_complete(1, 0), 0);
    CHECK_EQ_U64(test, bench_complete(1, 1), 8);
    for (unsigned index = 0; index < 8; index++) CHECK_EQ_U64(test, bench_group_of(index), 2 + index);
    CHECK_EQ_U64(test, bench_complete(1, 1), 1);
    CHECK_EQ_U64(test, bench_group_of(0), 10);
    CHECK_EQ_U64(test, bench_complete(1, 1), 0);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->flags, POS_CATEGORY_FLAG_LOCAL);
}

static void t_a_gone_category_listed_again_is_back(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK(test, bench_list_menu());
    CHECK_EQ_U64(test, bench_complete(BENCH_COCKTAILS, 1), 2);
    CHECK_EQ_U64(test, bench_category(BENCH_SOFT)->sync, ITEMS_SYNC_NONE);
    CHECK_EQ_U64(test, bench_list_count(), 2);
    CHECK_EQ_U64(test, bench_category(BENCH_SOFT)->flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(test, bench_category(BENCH_SOFT)->sync, ITEMS_SYNC_ON_POS);
}

static void t_a_waiting_update_fails_when_the_list_shows_extras(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_COCKTAILS, "Миксове");
    pos_put_category put = bench_listing(BENCH_COCKTAILS, 0, BENCH_ORDER_COCKTAILS);
    CHECK(test, bench_open_menu());
    CHECK(test, bench_list_menu());
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    CHECK_EQ_U64(test, changes_bench_put_category(&put), 2);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_SET);
    CHECK_EQ_U64(test, bench_failed_fact(1)->change, 1);
    CHECK_EQ_STR(test, bench_failed_fact(1)->reason, "it now has POS settings a change from here would erase");
    CHECK_EQ_U64(test, bench_category(BENCH_COCKTAILS)->sync, ITEMS_SYNC_FAILED);
    CHECK(test, bench_category_named(BENCH_COCKTAILS, "Коктейли"));
}

static unsigned put_cut_name(uint32_t group, const char *name) {
    pos_group put = {.group = group, .flags = POS_FLAG_NAME_CUT};
    changes_bench_copy(put.name, sizeof put.name, name);
    return bench_step(POS_PUT_CATEGORY_NAME, &put, sizeof put) == EVTEST_OK ? bench_facts() : UINT32_MAX;
}

static unsigned relist(uint32_t group, uint32_t prev_group, int32_t order) {
    pos_put_category put = bench_listing(group, prev_group, order);
    return changes_bench_put_category(&put);
}

static void t_a_waiting_update_fails_on_a_cut_name_without_a_rename(ctest_t *test) {
    pos_request_category_change reorder = bench_category_reorder(BENCH_HOT, 8);
    pos_request_category_change rename = bench_category_rename(BENCH_SOFT, "Сокове");
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_category_change(&reorder), 1);
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, put_cut_name(BENCH_HOT, "Hot drinks and teas"), 1);
    CHECK_EQ_U64(test, relist(BENCH_HOT, BENCH_COCKTAILS, BENCH_ORDER_HOT), 1);
    CHECK(test, bench_failed_is(0, 1, "its POS name is too long to send back; give a new name too"));
    CHECK_EQ_U64(test, put_cut_name(BENCH_SOFT, "Безалкохолни"), 1);
    CHECK_EQ_U64(test, relist(BENCH_SOFT, BENCH_HOT, BENCH_ORDER_SOFT), 0);
    CHECK_EQ_U64(test, bench_category(BENCH_SOFT)->sync, ITEMS_SYNC_WAITING);
}

CTEST_SUITE("changes_listing",
            {"category_put_rejects_bad_commands", t_category_put_rejects_bad_commands},
            {"category_put_with_a_reserved_byte_is_bad_command", t_category_put_with_a_reserved_byte_is_bad_command},
            {"put_of_an_unknown_group_is_refused_after_its_gone_facts",
             t_put_of_an_unknown_group_is_refused_after_its_gone_facts},
            {"category_put_lists_once_and_then_yields_nothing", t_category_put_lists_once_and_then_yields_nothing},
            {"a_gap_in_the_list_marks_at_most_six_categories_gone", t_a_gap_in_the_list_marks_at_most_six_categories_gone},
            {"a_previous_id_at_or_above_the_put_marks_nothing", t_a_previous_id_at_or_above_the_put_marks_nothing},
            {"complete_marks_at_most_eight_above_the_last_never_a_local",
             t_complete_marks_at_most_eight_above_the_last_never_a_local},
            {"a_gone_category_listed_again_is_back", t_a_gone_category_listed_again_is_back},
            {"a_waiting_update_fails_when_the_list_shows_extras", t_a_waiting_update_fails_when_the_list_shows_extras},
            {"a_waiting_update_fails_on_a_cut_name_without_a_rename", t_a_waiting_update_fails_on_a_cut_name_without_a_rename})
