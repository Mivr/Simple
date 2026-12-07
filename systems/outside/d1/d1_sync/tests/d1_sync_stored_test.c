#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { UNKNOWN_OPERATION = 99, SEQ_BASE = 100, CHANGE_BASE = 700 };

static d1_sync_sync image;
static d1_sync_sync before;

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static void fill(void) {
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < D1_SYNC_BOOK_CAP; index++) {
        image.book[index] = (d1_sync_sent){.seq = SEQ_BASE + index, .change = CHANGE_BASE + index,
                                           .operation = D1_OP_PUSH, .open = 1};
    }
    for (uint32_t index = 0; index < D1_SYNC_STREAMS; index++) image.stream[index].pages = UINT16_MAX;
    image.book_next = D1_SYNC_BOOK_CAP - 1u;
    image.call = 40;
    image.configured = 1;
}

static bool stored(uint16_t kind, const void *bytes, uint32_t length) {
    return d1_sync_bench_fold(kind, bytes, length, true) == EVTEST_OK;
}

static bool stored_again(uint16_t operation) {
    d1_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = operation;
    return stored(D1_PULL_AGAIN, &again, sizeof again);
}

static bool calls_of_others_fold_to_nothing(void) {
    d1_started started = {.call = 41, .operation = UNKNOWN_OPERATION};
    d1_ended ended = d1_sync_bench_ending(OUTCALL_OUTCOME_OK, HTTP_OK, 0, NULL);
    bool all = stored(D1_STARTED, &started, sizeof started);
    started = (d1_started){.call = 40, .operation = D1_OP_EVENTS};
    all = stored(D1_STARTED, &started, sizeof started) && all;
    ended.operation = D1_OP_EVENTS;
    all = stored(D1_ENDED, &ended, sizeof ended) && all;
    ended.operation = UNKNOWN_OPERATION;
    return stored(D1_ENDED, &ended, sizeof ended) && all;
}

static bool marks_of_others_fold_to_nothing(void) {
    d1_unsure unsure = {.change = CHANGE_BASE + D1_SYNC_BOOK_CAP};
    reservations_outcome outcome = {.change = CHANGE_BASE};
    bool all = stored(D1_UNSURE, &unsure, sizeof unsure);
    all = stored_again(D1_SYNC_OPERATION_NONE) && stored_again(D1_OP_CHECK) && all;
    all = stored_again(UNKNOWN_OPERATION) && all;
    return stored(OUTSIDE_FOREIGN_RESERVATIONS_APPLY, &outcome, sizeof outcome) && all;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    fill();
    CHECK(test, d1_sync_bench_preset(&image));
    before = *state();
    CHECK(test, calls_of_others_fold_to_nothing());
    CHECK(test, marks_of_others_fold_to_nothing());
    CHECK(test, memcmp(state(), &before, sizeof before) == 0);
}

static void t_book_index_on_a_stored_next_past_the_limit_is_refused(ctest_t *test) {
    d1_arg_change arg = bench_change_arg(BENCH_CHANGE, 0);
    d1_done_change done = bench_change_done(D1_DONE_APPLIED, BENCH_CHANGE);
    CHECK(test, d1_sync_bench_reset());
    fill();
    image.book_next = UINT32_MAX;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_PUSH, &arg));
    CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done), EVTEST_OK);
    CHECK_EQ_U64(test, state()->book[UINT32_MAX % D1_SYNC_BOOK_CAP].change, BENCH_CHANGE);
    CHECK_EQ_U64(test, state()->book_next, (UINT32_MAX % D1_SYNC_BOOK_CAP + 1u) % D1_SYNC_BOOK_CAP);
    CHECK(test, bench_unsure(BENCH_CHANGE));
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
}

static void t_sum_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    d1_arg_page arg = bench_page_arg(UINT16_MAX, D1_PAGE_GAPS_OK);
    d1_done_page done = bench_page_done(D1_DONE_ROWS, D1_SYNC_EVENTS_PAGE, 1);
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.stream[D1_SYNC_STREAM_EVENTS].pages = 0;
    image.stream[D1_SYNC_STREAM_EVENTS].skipped = UINT16_MAX;
    image.stream[D1_SYNC_STREAM_EVENTS].going = D1_SYNC_GOING_PAGES;
    image.left_s[D1_SYNC_COUNT_HOLD] = UINT32_MAX;
    done.skipped = UINT16_MAX;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_EVENTS, &arg));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_HOLD], UINT32_MAX);
    CHECK(test, bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done));
    CHECK_EQ_U64(test, state()->stream[D1_SYNC_STREAM_EVENTS].skipped, D1_SYNC_COUNT_MAX);
    memcpy(&arg, state()->stream[D1_SYNC_STREAM_EVENTS].next, sizeof arg);
    CHECK_EQ_U64(test, arg.page, D1_SYNC_COUNT_MAX);
    image = *state();
    image.push_rounds = UINT8_MAX;
    image.book[0] = (d1_sync_sent){.seq = 9, .change = BENCH_CHANGE, .operation = D1_OP_PUSH, .open = 1};
    CHECK(test, d1_sync_bench_preset(&image) && bench_unsure(BENCH_CHANGE));
    CHECK_EQ_U64(test, state()->push_rounds, 1);
    image = *state();
    image.book[0] = (d1_sync_sent){.seq = 9, .change = BENCH_CHANGE, .rounds = UINT8_MAX, .open = 1};
    CHECK(test, d1_sync_bench_preset(&image) && bench_unsure(BENCH_CHANGE));
    CHECK_EQ_U64(test, state()->push_rounds, UINT8_MAX);
}

static void t_doubling_on_a_stored_streak_past_the_limit_is_refused(ctest_t *test) {
    d1_arg_change arg = bench_change_arg(BENCH_CHANGE, UINT8_MAX);
    d1_done_change done = bench_change_done(D1_DONE_NOT_APPLIED, BENCH_CHANGE);
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.streak = UINT8_MAX;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_SERIES, NULL));
    CHECK(test, bench_end(OUTCALL_OUTCOME_TIMEOUT, 0, 0, NULL));
    CHECK_EQ_U64(test, state()->streak, D1_SYNC_STREAK_MAX);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_MAX_S);
    CHECK(test, bench_open_call(D1_OP_CHECK, &arg) && bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], D1_SYNC_RETRY_MAX_S);
    done.verdict = D1_DONE_UNSURE;
    CHECK(test, bench_open_call(D1_OP_PUSH, &arg) && bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done));
    CHECK_EQ_U64(test, state()->push_rounds, UINT8_MAX);
    CHECK_EQ_I64(test, d1_sync_wait_s(UINT8_MAX, UINT32_MAX), D1_SYNC_RETRY_AFTER_MAX_S);
    CHECK_EQ_I64(test, d1_sync_wait_s(0, 0), D1_SYNC_RETRY_FIRST_S);
}

static int64_t from_ms_of(int64_t cursor_ms) {
    d1_started chosen;
    d1_arg_changed arg;
    d1_sync_clock clock = {.now_utc = BENCH_NOW, .step_s = 1};
    image = *state();
    image.cursor_ms = cursor_ms;
    if (!d1_sync_pick(&image, bench_venue(), &clock, &chosen) || chosen.operation != D1_OP_RESV_CHANGED) return -1;
    memcpy(&arg, chosen.arg, sizeof arg);
    return arg.from_ms;
}

static void t_difference_on_a_stored_time_past_the_limit_is_refused(ctest_t *test) {
    clock_tick tick = {.missed = UINT32_MAX};
    d1_arg_changed arg = bench_changed_arg(INT64_MIN, 0);
    d1_done_changed done = bench_changed_done(1, INT64_MAX, 4);
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_I64(test, from_ms_of(INT64_MIN), 0);
    CHECK_EQ_I64(test, from_ms_of(INT64_MAX), INT64_MAX - D1_SYNC_OVERLAP_MS);
    image = *state();
    image.cursor_ms = 5000;
    CHECK(test, d1_sync_bench_preset(&image) && d1_sync_bench_pull_again(D1_OP_RESV_CHANGED, &arg));
    CHECK_EQ_I64(test, state()->cursor_ms, 0);
    CHECK(test, bench_open_call(D1_OP_RESV_CHANGED, &arg) && bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done));
    CHECK_EQ_I64(test, state()->cursor_ms, INT64_MAX);
    image = *state();
    for (uint32_t count = 0; count < D1_SYNC_COUNTS; count++) image.left_s[count] = UINT32_MAX;
    image.fresh = 0;
    CHECK(test, d1_sync_bench_preset(&image));
    CHECK_EQ_I64(test, d1_sync_bench_fold(D1_CLOCK_TICK, &tick, sizeof tick, false), EVTEST_OK);
    for (uint32_t count = 0; count < D1_SYNC_COUNTS; count++) CHECK_EQ_U64(test, state()->left_s[count], 0);
}

static void t_an_unknown_stored_operation_does_not_stall_the_calls(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.operation = UNKNOWN_OPERATION;
    image.call = 7;
    image.left_s[D1_SYNC_COUNT_CALL] = D1_SYNC_GIVE_UP_S;
    CHECK(test, d1_sync_bench_preset(&image) && d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, d1_sync_bench_chosen().operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_U64(test, d1_sync_bench_chosen().call, 8);
    CHECK_EQ_U64(test, state()->operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_OP_RESV_CHANGED);
}

CTEST_SUITE("d1_sync_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"book_index_on_a_stored_next_past_the_limit_is_refused",
             t_book_index_on_a_stored_next_past_the_limit_is_refused},
            {"sum_on_a_stored_count_past_the_limit_is_refused", t_sum_on_a_stored_count_past_the_limit_is_refused},
            {"doubling_on_a_stored_streak_past_the_limit_is_refused",
             t_doubling_on_a_stored_streak_past_the_limit_is_refused},
            {"difference_on_a_stored_time_past_the_limit_is_refused",
             t_difference_on_a_stored_time_past_the_limit_is_refused},
            {"an_unknown_stored_operation_does_not_stall_the_calls",
             t_an_unknown_stored_operation_does_not_stall_the_calls})
