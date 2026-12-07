#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum {
    ASKED = BENCH_NOON + 100,
    NEW_POS_ID = 5003,
    CATEGORY_KEY = 1,
    LOCAL_CHANGE = 9,
    LOCAL_KEY = 2,
    NEW_GROUP = 40,
    RECEIPTS = 300,
    FIRST_RECEIPT = 60001
};

static uint16_t failing_operation;
static uint8_t failing_outcome;
static uint32_t failing_times;

static void put_done(icash_ended *ended, const icash_done *done) {
    memcpy(ended->done, done, sizeof ended->done);
}

static bool failed_now(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_NONE, 0, 0);
    if (call->operation != failing_operation || failing_times == 0) return false;
    failing_times--;
    ended->outcome = failing_outcome;
    if (failing_outcome == OUTCALL_OUTCOME_REFUSED) done.answer = ICASH_ANSWER_CHANGE_REFUSED;
    if (failing_outcome == OUTCALL_OUTCOME_REFUSED) (void)bench_pos_change_failed(call->arg.item_id);
    put_done(ended, &done);
    return true;
}

static uint32_t key_of(uint32_t change) {
    outside_money_change_info info;
    return outside_money_change_get(bench_money(), change, &info) ? info.key : 0u;
}

static void answer_pos(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_CHANGE_DONE, 0, 0);
    if (failed_now(call, ended)) return;
    if (call->operation == ICASH_OP_ADD) {
        done.pos_id = NEW_POS_ID;
        (void)bench_pos_change_done(call->arg.item_id, key_of(call->arg.item_id), NEW_POS_ID);
    } else if (call->operation == ICASH_OP_UPDATE) {
        (void)bench_pos_change_done(call->arg.item_id, key_of(call->arg.item_id), BENCH_POS_ID);
    } else if (call->operation == ICASH_OP_GROUP_ADD) {
        done.pos_id = NEW_GROUP;
        (void)bench_pos_category_done(call->arg.item_id, POS_GROUP_LOCAL + CATEGORY_KEY, NEW_GROUP);
    } else {
        return;
    }
    put_done(ended, &done);
}

static void answer_groups(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 1);
    if (call->operation != ICASH_OP_GROUPS) {
        answer_pos(call, ended);
        return;
    }
    if (failed_now(call, ended)) return;
    done.total = 1;
    done.put = 1;
    done.last_id = BENCH_GROUP;
    put_done(ended, &done);
}

static bool warm(void) {
    failing_times = 0;
    if (!icash_sync_scene_open()) return false;
    icash_sync_scene_run(BENCH_NOON, ASKED, answer_groups);
    return icash_sync_scene_count() == 5 && icash_sync_scene_state()->groups_listed == 1;
}

static bool fail_next(uint16_t operation, uint8_t outcome, uint32_t times) {
    failing_operation = operation;
    failing_outcome = outcome;
    failing_times = times;
    return true;
}

static void t_a_new_item_is_pushed_at_once_and_pulled_right_after(ctest_t *test) {
    CHECK(test, warm() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    icash_sync_scene_tick(ASKED, 0, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(ASKED, 0)->at_utc, ASKED);
    icash_sync_scene_tick(ASKED + 1, 0, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, icash_sync_scene_nth_from(ASKED, 1)->arg.offset, 0);
    CHECK_EQ_U64(test, outside_money_next_waiting(bench_money(), 0), 0);
}

static void t_a_price_change_is_pushed_as_an_update_then_pulled(ctest_t *test) {
    CHECK(test, warm() && bench_pos_item(BENCH_KEY, BENCH_POS_ID));
    CHECK(test, bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_UPDATE));
    icash_sync_scene_run(ASKED, ASKED + 3, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 0), ICASH_OP_UPDATE);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, outside_money_next_waiting(bench_money(), 0), 0);
}

static void t_an_add_that_timed_out_and_did_not_land_is_sent_after_pull(ctest_t *test) {
    CHECK(test, warm() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, fail_next(ICASH_OP_ADD, OUTCALL_OUTCOME_TIMEOUT, 1));
    icash_sync_scene_run(ASKED, ASKED + 200, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(ASKED, 1)->at_utc, ASKED + ICASH_SYNC_RETRY_BASE_S + 1);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 2), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 3), ICASH_OP_ADD);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 4), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_ADD, ASKED, ASKED + 200), 2);
    CHECK_EQ_U64(test, outside_money_next_waiting(bench_money(), 0), 0);
}

static void t_a_push_that_keeps_failing_is_retried_with_a_growing_delay(ctest_t *test) {
    const int64_t waits[] = {61, 121, 241, 481, 901, 901};
    bool all = true;
    CHECK(test, warm() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, fail_next(ICASH_OP_ADD, OUTCALL_OUTCOME_UNAUTHORIZED, 7));
    icash_sync_scene_run(ASKED, ASKED + 3600, answer_groups);
    for (uint32_t index = 0; index < 6; index++) {
        const scene_call *before = icash_sync_scene_nth_from(ASKED, index), *after = icash_sync_scene_nth_from(ASKED, index + 1u);
        all = all && before != NULL && after != NULL && before->operation == ICASH_OP_ADD;
        all = all && after->at_utc - before->at_utc == waits[index];
    }
    CHECK(test, all);
}

static void t_a_refused_push_fails_the_change_without_a_back_off(ctest_t *test) {
    CHECK(test, warm() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, fail_next(ICASH_OP_ADD, OUTCALL_OUTCOME_REFUSED, 1));
    icash_sync_scene_run(ASKED, ASKED + 300, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(ASKED, 1)->at_utc, ASKED + 1);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_ADD, ASKED, ASKED + 300), 1);
    CHECK_EQ_U64(test, icash_sync_scene_state()->fail_streak, 0);
}

static void t_a_cold_start_pulls_before_it_pushes_a_waiting_add(ctest_t *test) {
    const uint16_t order[] = {ICASH_OP_GROUPS, ICASH_OP_ITEMS, ICASH_OP_ADD, ICASH_OP_GROUPS, ICASH_OP_ITEMS};
    bool same = true;
    CHECK(test, icash_sync_scene_open() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    failing_times = 0;
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 5, answer_groups);
    for (uint32_t index = 0; index < 5; index++) same = scene_op_from(0, index) == order[index] && same;
    CHECK(test, same);
    CHECK_EQ_U64(test, outside_money_next_waiting(bench_money(), 0), 0);
}

static bool new_category_with_a_product(void) {
    return bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials") &&
           bench_pos_add_into(LOCAL_CHANGE, LOCAL_KEY, POS_GROUP_LOCAL + CATEGORY_KEY);
}

static void t_a_new_category_reaches_the_pos_before_the_product_in_it(ctest_t *test) {
    CHECK(test, warm() && new_category_with_a_product());
    icash_sync_scene_run(ASKED, ASKED + 10, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 0), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 1), ICASH_OP_ADD);
    CHECK_EQ_U64(test, icash_sync_scene_nth_from(ASKED, 1)->arg.item_id, LOCAL_CHANGE);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 2), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 3), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, outside_money_next_waiting(bench_money(), 0), 0);
}

static void t_a_lost_category_add_is_listed_before_it_is_sent_again(ctest_t *test) {
    CHECK(test, warm() && new_category_with_a_product());
    CHECK(test, fail_next(ICASH_OP_GROUP_ADD, OUTCALL_OUTCOME_TIMEOUT, 1));
    icash_sync_scene_run(ASKED, ASKED + 100, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 0), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 2), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, scene_op_from(ASKED, 3), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(test, icash_sync_scene_state()->groups_before_push, 0);
}

static void t_a_failing_group_list_holds_back_category_pushes_only(ctest_t *test) {
    CHECK(test, icash_sync_scene_open() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials"));
    CHECK(test, fail_next(ICASH_OP_GROUPS, OUTCALL_OUTCOME_BAD_ANSWER, 100));
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 100, answer_groups);
    CHECK_EQ_U64(test, scene_op_from(0, 0), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, scene_op_from(0, 1), ICASH_OP_ITEMS);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(0, 1)->at_utc, BENCH_NOON + ICASH_SYNC_RETRY_BASE_S + 1);
    CHECK_EQ_U64(test, scene_op_from(0, 2), ICASH_OP_ADD);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_GROUP_ADD, BENCH_NOON, BENCH_NOON + 100), 0);
    CHECK_EQ_U64(test, icash_sync_scene_state()->groups_listed, 0);
}

static void answer_receipt(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    if (call->operation == ICASH_OP_RECEIPT) done.status = MONEY_RECEIPT_COMPLETE;
    put_done(ended, &done);
}

static void queue_the_night(int64_t now_s) {
    icash_queued queued;
    for (uint32_t first = 0; first < RECEIPTS; first += ICASH_LISTED_IDS) {
        memset(&queued, 0, sizeof queued);
        queued.listing = ICASH_LISTING_COMPLETED;
        for (uint32_t index = first; index < RECEIPTS && index < first + ICASH_LISTED_IDS; index++) {
            queued.ids[queued.count++] = FIRST_RECEIPT + index;
        }
        icash_sync_scene_fold(&icash_queued_entry, &queued, now_s);
    }
}

static void t_a_first_start_after_the_night_reads_all_of_it_in_one_window(ctest_t *test) {
    int64_t start = BENCH_NOON + 600;
    CHECK(test, icash_sync_scene_open());
    queue_the_night(start);
    CHECK_EQ_U64(test, icash_sync_queue_len(icash_sync_scene_state()), RECEIPTS);
    icash_sync_scene_run(start, start + ICASH_SYNC_DETAIL_WINDOW_S, answer_receipt);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_RECEIPT, start, start + 600), RECEIPTS);
    CHECK(test, scene_most_in_window(ICASH_OP_RECEIPT, ICASH_SYNC_DETAIL_WINDOW_S) <= ICASH_SYNC_DETAIL_BUDGET);
    CHECK_EQ_U64(test, icash_sync_queue_len(icash_sync_scene_state()), 0);
}

CTEST_SUITE("icash_sync_scene_push",
            {"a_new_item_is_pushed_at_once_and_pulled_right_after", t_a_new_item_is_pushed_at_once_and_pulled_right_after},
            {"a_price_change_is_pushed_as_an_update_then_pulled", t_a_price_change_is_pushed_as_an_update_then_pulled},
            {"an_add_that_timed_out_and_did_not_land_is_sent_after_pull",
             t_an_add_that_timed_out_and_did_not_land_is_sent_after_pull},
            {"a_push_that_keeps_failing_is_retried_with_a_growing_delay",
             t_a_push_that_keeps_failing_is_retried_with_a_growing_delay},
            {"a_refused_push_fails_the_change_without_a_back_off", t_a_refused_push_fails_the_change_without_a_back_off},
            {"a_cold_start_pulls_before_it_pushes_a_waiting_add", t_a_cold_start_pulls_before_it_pushes_a_waiting_add},
            {"a_new_category_reaches_the_pos_before_the_product_in_it",
             t_a_new_category_reaches_the_pos_before_the_product_in_it},
            {"a_lost_category_add_is_listed_before_it_is_sent_again",
             t_a_lost_category_add_is_listed_before_it_is_sent_again},
            {"a_failing_group_list_holds_back_category_pushes_only",
             t_a_failing_group_list_holds_back_category_pushes_only},
            {"a_first_start_after_the_night_reads_all_of_it_in_one_window",
             t_a_first_start_after_the_night_reads_all_of_it_in_one_window})
