#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static icash_sync_sync image;
static icash_sync_sync before;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static bool start(uint16_t operation, uint32_t item) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = item;
    return bench_in_flight(operation, &arg);
}

static void fill(void) {
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < ICASH_SYNC_QUEUE_CAP; index++) image.queue[index] = 90000 + index;
    for (uint32_t index = 0; index < ICASH_SYNC_FETCHED_CAP; index++) image.fetched[index].receipt = 80000 + index;
    for (uint32_t index = 0; index < ICASH_SYNC_BOOK_CAP; index++) {
        image.book[index] = (icash_sync_sent){.seq = 100 + index, .change = 700 + index, .operation = ICASH_OP_ADD};
    }
    image.queue_len = ICASH_SYNC_QUEUE_CAP;
    image.queue_head = ICASH_SYNC_QUEUE_CAP - 1u;
    image.fetched_next = ICASH_SYNC_FETCHED_CAP - 1u;
    image.book_next = ICASH_SYNC_BOOK_CAP - 1u;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    icash_queued queued = {.listing = ICASH_LISTING_OPEN, .count = UINT8_MAX, .ids = {1, 2, 3}};
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_unsure unsure = {.change = 701, .operation = ICASH_OP_ADD};
    CHECK(test, bench_reset());
    fill();
    CHECK(test, bench_preset(&image));
    before = *state();
    CHECK_EQ_I64(test, bench_fold(ICASH_QUEUED, &queued, sizeof queued, true), EVTEST_OK);
    arg.item_id = 4;
    CHECK(test, icash_sync_bench_pull_again(ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_I64(test, bench_fold(ICASH_UNSURE, &unsure, sizeof unsure, true), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 90000 + ICASH_SYNC_QUEUE_CAP - 1u);
}

static void t_queue_index_on_a_stored_head_past_the_limit_is_refused(ctest_t *test) {
    const uint32_t receipt = 77;
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    CHECK(test, bench_reset());
    fill();
    image.queue_head = UINT16_MAX;
    image.queue_len = UINT16_MAX;
    image.fetched_next = UINT16_MAX;
    image.book_next = UINT32_MAX;
    CHECK(test, bench_preset(&image));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), ICASH_SYNC_QUEUE_CAP);
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0));
    CHECK_EQ_U64(test, state()->pass_overflow, 1);
    CHECK(test, start(ICASH_OP_RECEIPT, icash_sync_queue_head(state())));
    CHECK(test, bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), ICASH_SYNC_QUEUE_CAP - 1u);
    CHECK(test, state()->queue_head < ICASH_SYNC_QUEUE_CAP);
    CHECK(test, state()->fetched_next < ICASH_SYNC_FETCHED_CAP);
}

static void t_sum_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_UNSORTED, 100);
    icash_arg arg = bench_arg(BENCH_EVENING, 1);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_ITEMS, &arg));
    image = *state();
    image.skipped = UINT32_MAX;
    image.pull_offset = UINT32_MAX - 5u;
    image.pull_count = UINT32_MAX;
    image.detail_calls = UINT32_MAX;
    image.detail_window_utc = BENCH_EVENING;
    image.pull_active = 1;
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    done.skipped = 9;
    done.put = 100;
    CHECK(test, bench_preset(&image) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->skipped, UINT32_MAX);
    CHECK_EQ_U64(test, state()->pull_count, UINT32_MAX);
    CHECK_EQ_U64(test, state()->pull_active, 0);
    arg.offset = 0;
    CHECK(test, bench_in_flight(ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_U64(test, state()->detail_calls, UINT32_MAX);
}

static void t_doubling_on_a_stored_streak_past_the_limit_is_refused(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_NONE, 0, 0);
    CHECK(test, bench_reset() && start(ICASH_OP_OPEN, 0));
    image = *state();
    image.fail_streak = UINT8_MAX;
    image.limited_streak = UINT8_MAX;
    image.relogins = UINT8_MAX;
    image.head_attempts = UINT8_MAX;
    CHECK(test, bench_preset(&image) && bench_finish(&done, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_CAP_S);
    CHECK_EQ_U64(test, state()->fail_streak, ICASH_SYNC_STREAK_MAX);
    CHECK(test, start(ICASH_OP_OPEN, 0) && icash_sync_bench_limited(0));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_CAP_S);
    CHECK_EQ_U64(test, state()->limited_streak, ICASH_SYNC_STREAK_MAX);
    done.answer = ICASH_ANSWER_SESSION_LOST;
    CHECK(test, start(ICASH_OP_OPEN, 0) && bench_finish(&done, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->relogins, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
}

static bool runs_at(int64_t newest_utc, int64_t now_s) {
    image = *state();
    image.newest_utc = newest_utc;
    return icash_sync_running(&image, icash_sync_bench_venue(), now_s);
}

static uint16_t op_of_image(void) {
    icash_sync_world world = {.money = bench_money(), .venue = icash_sync_bench_venue()};
    icash_sync_clock clock = {.now_utc = BENCH_EVENING, .step_s = 1};
    icash_started chosen;
    return icash_sync_pick(&image, &world, &clock, &chosen) ? chosen.operation : (uint16_t)ICASH_SYNC_OPERATION_NONE;
}

static void t_difference_on_a_stored_time_past_the_limit_is_refused(ctest_t *test) {
    calendar_event_set early = bench_cal_core(1, INT64_MIN, INT64_MIN + 10, BENCH_CAL_PUBLISHED);
    calendar_event_set late = bench_cal_core(2, INT64_MAX - 10, INT64_MAX, BENCH_CAL_PUBLISHED);
    CHECK(test, bench_reset());
    CHECK_EQ_I64(test, bench_fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &early, sizeof early, true), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &late, sizeof late, true), EVTEST_OK);
    CHECK(test, !runs_at(INT64_MIN, BENCH_EVENING));
    CHECK(test, runs_at(INT64_MAX, BENCH_EVENING));
    CHECK(test, !runs_at(BENCH_EVENING, INT64_MAX));
    CHECK(test, !runs_at(BENCH_EVENING, INT64_MIN));
    image = *state();
    image.detail_window_utc = INT64_MIN;
    image.detail_calls = ICASH_SYNC_DETAIL_BUDGET;
    image.queue_len = 1;
    image.queue[0] = 5;
    CHECK_EQ_U64(test, op_of_image(), ICASH_OP_RECEIPT);
    image.detail_window_utc = INT64_MAX;
    CHECK(test, op_of_image() != ICASH_OP_RECEIPT);
}

static void t_a_pass_on_stored_times_past_the_limit_is_refused(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    icash_arg arg = bench_arg(INT64_MIN, 0);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_COMPLETED, &arg) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_I64(test, state()->mark_utc, 0);
    arg.now_utc = INT64_MAX;
    done.newest_utc = INT64_MAX;
    CHECK(test, bench_in_flight(ICASH_OP_COMPLETED, &arg) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_I64(test, state()->mark_utc, INT64_MAX - ICASH_SYNC_COMPLETE_LAG_S);
    arg.now_utc = INT64_MIN;
    CHECK(test, bench_in_flight(ICASH_OP_RECEIPT, &arg) && icash_sync_bench_limited(0));
    CHECK(test, state()->left_s[ICASH_SYNC_COUNT_PAUSE] >= ICASH_SYNC_DETAIL_PAUSE_S);
}

CTEST_SUITE("icash_sync_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"queue_index_on_a_stored_head_past_the_limit_is_refused",
             t_queue_index_on_a_stored_head_past_the_limit_is_refused},
            {"sum_on_a_stored_count_past_the_limit_is_refused", t_sum_on_a_stored_count_past_the_limit_is_refused},
            {"doubling_on_a_stored_streak_past_the_limit_is_refused",
             t_doubling_on_a_stored_streak_past_the_limit_is_refused},
            {"difference_on_a_stored_time_past_the_limit_is_refused",
             t_difference_on_a_stored_time_past_the_limit_is_refused},
            {"a_pass_on_stored_times_past_the_limit_is_refused", t_a_pass_on_stored_times_past_the_limit_is_refused})
