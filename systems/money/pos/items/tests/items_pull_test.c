#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static items_menu before;

static bool pull_ten(void) {
    bool pulled = items_bench_open() && bench_put_group(BENCH_SOFT, "Безалкохолни") == EVTEST_OK;
    for (uint32_t pos_id = 10; pos_id <= 100; pos_id += 10) {
        items_bench_pull(pos_id, pos_id - 10u, 100, BENCH_SOFT);
        pulled = pulled && items_bench_put_name(pos_id, "Сок") == EVTEST_OK;
    }
    return pulled && bench_pull_complete(100, 10) == EVTEST_OK && items_bench_outputs() == 0;
}

static void t_a_gap_marks_the_skipped_items_at_most_six_per_put(ctest_t *test) {
    pos_put_item put = bench_item(90, 0, 100, BENCH_SOFT);
    CHECK(test, pull_ten());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 6);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_ITEM_GONE);
    CHECK_EQ_U64(test, bench_key_of(0), 1);
    CHECK_EQ_U64(test, bench_key_of(5), 6);
    CHECK_EQ_U64(test, items_bench_view(6).sale, ITEMS_SALE_GONE);
    CHECK_EQ_U64(test, items_bench_view(7).sale, ITEMS_SALE_ON);
    put.prev_pos_id = 50;
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_key_of(0), 7);
    CHECK_EQ_U64(test, bench_key_of(1), 8);
}

static void t_prev_at_or_above_the_put_marks_nothing(ctest_t *test) {
    pos_put_item put = bench_item(50, 50, 100, BENCH_SOFT);
    CHECK(test, pull_ten());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
    put.prev_pos_id = 90;
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
}

static void t_pull_complete_marks_above_the_last_at_most_eight(ctest_t *test) {
    CHECK(test, pull_ten());
    CHECK_EQ_I64(test, bench_pull_complete(10, 1), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 8);
    CHECK_EQ_U64(test, bench_key_of(0), 2);
    CHECK_EQ_U64(test, bench_key_of(7), 9);
    CHECK_EQ_I64(test, bench_pull_complete(10, 1), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_key_of(0), 10);
    CHECK_EQ_I64(test, bench_pull_complete(10, 1), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
}

static void t_an_empty_pull_marks_nothing(ctest_t *test) {
    CHECK(test, pull_ten());
    CHECK_EQ_I64(test, bench_pull_complete(0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
}

static void t_local_and_never_pulled_items_are_never_marked(ctest_t *test) {
    CHECK(test, pull_ten());
    CHECK(test, bench_local_add(1, 11, "Айрян"));
    CHECK(test, bench_change_applied(1, 11, 105, POS_APPLIED_DONE));
    CHECK(test, bench_local_add(2, 12, "Кефир"));
    CHECK_EQ_I64(test, bench_pull_complete(100, 10), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
    CHECK_EQ_U64(test, items_bench_view(11).sale, ITEMS_SALE_ON);
    CHECK_EQ_U64(test, items_bench_view(12).sale, ITEMS_SALE_ON);
}

static void t_a_gone_item_put_again_is_back(ctest_t *test) {
    pos_put_item put = bench_item(100, 90, 100, BENCH_SOFT);
    CHECK(test, pull_ten());
    CHECK_EQ_I64(test, bench_pull_complete(90, 9), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_view(10).sale, ITEMS_SALE_GONE);
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_set(0).flags, 0);
    CHECK_EQ_U64(test, items_bench_view(10).sale, ITEMS_SALE_ON);
}

static void t_an_item_gone_while_its_change_waits_ends_the_change(ctest_t *test) {
    CHECK(test, pull_ten());
    CHECK(test, bench_change_set(1, 3, POS_CHANGE_UPDATE, POS_FIELD_PRICE));
    CHECK_EQ_I64(test, bench_pull_complete(20, 2), EVTEST_OK);
    CHECK_EQ_U64(test, bench_key_of(0), 3);
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, items_bench_view(3).sync, ITEMS_SYNC_NONE);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    pos_put_item put = bench_item(60, BENCH_MOJITO, 450, BENCH_SOFT);
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    bench_copy(put.inv, sizeof put.inv, "CLUB-5");
    memcpy(&before, items_bench_menu(), sizeof before);
    items_bench_refusing(true);
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_REFUSED);
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, items_bench_change(5).kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), 60), 0);
    items_bench_refusing(false);
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_change(5).kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, items_bench_change(5).state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), 60), 5);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, pull_ten());
    CHECK(test, bench_local_add(1, 11, "Айрян"));
    CHECK(test, items_bench_category_add(1, 1, "Сокове"));
    CHECK_EQ_I64(test, bench_pull_complete(50, 5), EVTEST_OK);
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(items_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("items_pull",
    {"a_gap_marks_the_skipped_items_at_most_six_per_put", t_a_gap_marks_the_skipped_items_at_most_six_per_put},
    {"prev_at_or_above_the_put_marks_nothing", t_prev_at_or_above_the_put_marks_nothing},
    {"pull_complete_marks_above_the_last_at_most_eight", t_pull_complete_marks_above_the_last_at_most_eight},
    {"an_empty_pull_marks_nothing", t_an_empty_pull_marks_nothing},
    {"local_and_never_pulled_items_are_never_marked", t_local_and_never_pulled_items_are_never_marked},
    {"a_gone_item_put_again_is_back", t_a_gone_item_put_again_is_back},
    {"an_item_gone_while_its_change_waits_ends_the_change", t_an_item_gone_while_its_change_waits_ends_the_change},
    {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state})
