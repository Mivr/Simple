#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { NOON = BENCH_NOON, DAY = BENCH_DAY, GARBAGE = 0xA5 };

static viva_sync_sync image;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static void t_streak_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.fail_streak = UINT8_MAX;
    image.limited_streak = UINT8_MAX;
    image.skipped = UINT32_MAX;
    image.failing = 1;
    image.failing_age_s = UINT32_MAX;
    CHECK(test, viva_sync_bench_preset(&image) && bench_call(VIVA_OP_WALLETS));
    CHECK(test, viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->fail_streak, VIVA_SYNC_STREAK_MAX);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_CAP_S);
    CHECK(test, bench_call(VIVA_OP_WALLETS) && bench_limited(0));
    CHECK_EQ_U64(test, state()->limited_streak, VIVA_SYNC_STREAK_MAX);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_CAP_S);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, state()->failing_age_s, UINT32_MAX);
}

static void t_window_on_a_stored_size_past_the_limit_is_refused(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, viva_sync_bench_reset() && bench_mark(NOON - 3 * DAY));
    image = *state();
    image.window_s = UINT32_MAX;
    for (uint32_t count = VIVA_SYNC_COUNT_WALLETS; count < VIVA_SYNC_COUNTS; count++) image.left_s[count] = UINT32_MAX;
    CHECK(test, viva_sync_bench_preset(&image) && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.to_utc - arg.from_utc, VIVA_SYNC_WINDOW_MAX_S);
    image.window_s = 1;
    CHECK(test, viva_sync_bench_preset(&image) && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.to_utc - arg.from_utc, VIVA_SYNC_WINDOW_MIN_S);
    CHECK(test, viva_sync_bench_in_flight(started.operation, &arg) && bench_finish_rows(0));
    CHECK_EQ_U64(test, state()->window_s, 2 * VIVA_SYNC_WINDOW_MIN_S);
}

static void t_index_on_a_stored_raised_count_past_the_book_is_refused(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.n_raised = UINT32_MAX;
    for (uint32_t index = 0; index < VIVA_SYNC_RAISED_CAP; index++) image.raised[index] = (int32_t)(1000 + index);
    image.n_ignored = UINT32_MAX;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK(test, viva_sync_raised(state(), 1000 + VIVA_SYNC_RAISED_CAP - 1));
    CHECK(test, !viva_sync_raised(state(), 1000 + VIVA_SYNC_RAISED_CAP));
    CHECK_EQ_I64(test, viva_sync_bench_opened(5000), EVTEST_OK);
    CHECK(test, viva_sync_raised(state(), 5000));
    CHECK(test, !viva_sync_raised(state(), 1000));
    CHECK_EQ_I64(test, viva_sync_bench_opened(10), EVTEST_OK);
    CHECK(test, !viva_sync_raised(state(), 10));
    CHECK_EQ_U64(test, state()->n_ignored, UINT32_MAX);
}

static void t_tables_full_of_stored_garbage_are_read_by_their_flags(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    memset(image.asked, GARBAGE, sizeof image.asked);
    memset(image.pending, GARBAGE, sizeof image.pending);
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), VIVA_SYNC_ASKED_CAP);
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_NONE);
    CHECK_EQ_I64(test, viva_sync_bench_refusal(1, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), VIVA_SYNC_ASKED_CAP);
}

static void t_operation_on_a_stored_value_past_the_limit_is_no_call(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.operation = UINT16_MAX;
    image.left_s[VIVA_SYNC_COUNT_CALL] = 0;
    image.call = UINT32_MAX;
    CHECK(test, viva_sync_bench_preset(&image) && bench_tick(0));
    CHECK_EQ_U64(test, bench_chosen().operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, bench_chosen().call, 1);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, state()->call, 1);
}

static void t_times_on_stored_extremes_stay_in_range(ctest_t *test) {
    viva_arg arg;
    viva_started started;
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.pass_active = 1;
    image.pass_cursor_utc = INT64_MAX - 1;
    image.pass_to_utc = INT64_MAX;
    image.pass_started_utc = INT64_MIN;
    CHECK(test, viva_sync_bench_preset(&image) && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.to_utc, INT64_MAX);
    CHECK_EQ_I64(test, arg.mark_utc, 0);
    CHECK(test, bench_pull_again(VIVA_OP_SALES, &arg));
    CHECK_EQ_I64(test, state()->pass_cursor_utc, INT64_MAX - 1);
}

static void t_stored_records_with_extreme_fields_change_only_their_own(ctest_t *test) {
    viva_ended ended;
    viva_pull_again again;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_ACCOUNT_TXNS));
    ended = bench_ending(UINT8_MAX, UINT8_MAX, NULL);
    ended.retry_after_s = UINT16_MAX;
    ended.http_status = UINT16_MAX;
    memset(ended.done, GARBAGE, sizeof ended.done);
    CHECK_EQ_I64(test, viva_sync_bench_fold(VIVA_ENDED, &ended, sizeof ended, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK(test, state()->left_s[VIVA_SYNC_COUNT_RETRY] <= VIVA_SYNC_RETRY_CAP_S);
    memset(&again, 0, sizeof again);
    memset(again.arg, GARBAGE, sizeof again.arg);
    again.operation = VIVA_OP_ACCOUNT_TXNS;
    CHECK_EQ_I64(test, viva_sync_bench_fold(VIVA_PULL_AGAIN, &again, sizeof again, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->account_wanted, 1);
    again.operation = VIVA_OP_SALES;
    CHECK_EQ_I64(test, viva_sync_bench_fold(VIVA_PULL_AGAIN, &again, sizeof again, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->pass_wanted, 1);
}

CTEST_SUITE("viva_sync_stored",
            {"streak_on_a_stored_count_past_the_limit_is_refused", t_streak_on_a_stored_count_past_the_limit_is_refused},
            {"window_on_a_stored_size_past_the_limit_is_refused", t_window_on_a_stored_size_past_the_limit_is_refused},
            {"index_on_a_stored_raised_count_past_the_book_is_refused",
             t_index_on_a_stored_raised_count_past_the_book_is_refused},
            {"tables_full_of_stored_garbage_are_read_by_their_flags",
             t_tables_full_of_stored_garbage_are_read_by_their_flags},
            {"operation_on_a_stored_value_past_the_limit_is_no_call",
             t_operation_on_a_stored_value_past_the_limit_is_no_call},
            {"times_on_stored_extremes_stay_in_range", t_times_on_stored_extremes_stay_in_range},
            {"stored_records_with_extreme_fields_change_only_their_own",
             t_stored_records_with_extreme_fields_change_only_their_own})
