#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;
static const int64_t go_fits_until = INT64_MAX - 20000000;
static outcall_calls before;

static uint32_t go_call(uint32_t nth) {
    return outcall_bench_go_at(nth).call;
}

static uint32_t done_call(uint32_t nth) {
    return outcall_bench_done_at(nth).call;
}

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
}

static void fold_want(ctest_t *test, uint32_t call, uint16_t service) {
    outcall_want want = outcall_bench_want_of(call, service, UINT32_MAX, UINT8_MAX);
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_WANT, &want, sizeof want, INT64_MIN), EVTEST_OK);
}

static void fold_go(ctest_t *test, uint32_t call, int64_t deadline_us, int64_t time_us) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.call = call;
    sent.service = 1;
    sent.start_by_us = INT64_MIN;
    sent.deadline_us = deadline_us;
    sent.budget_ms = UINT32_MAX;
    sent.attempt = UINT8_MAX;
    sent.starts = UINT64_MAX;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_GO, &sent, sizeof sent, time_us), EVTEST_OK);
}

static bool nothing_out(void) {
    return evtest_output_count(&outcall_bench_kit()->bench) == 0u;
}

static void check_lost(ctest_t *test, uint32_t call) {
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).call, call);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
}

static void tick_to_lost(ctest_t *test, uint32_t call, int64_t time_us, uint32_t ticks) {
    for (uint32_t tick = 1; tick < ticks; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(time_us, 0), EVTEST_OK);
        CHECK(test, nothing_out());
    }
    CHECK_EQ_I64(test, outcall_bench_tick(time_us, 0), EVTEST_OK);
    check_lost(test, call);
}

static void t_a_stored_go_with_a_deadline_near_int64_max_ends_35_seconds_after_it(ctest_t *test) {
    open_started(test);
    fold_want(test, 1, 1);
    fold_go(test, 1, INT64_MAX - 1, outcall_bench_t0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, OUTCALL_QUEUE_WAIT_MAX_S);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 1);
    tick_to_lost(test, 1, outcall_bench_t0 + second, 36);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).attempts, 1);
}

static void t_a_stored_go_with_a_deadline_at_int64_max_saturates(ctest_t *test) {
    open_started(test);
    fold_want(test, 2, 1);
    fold_go(test, 2, INT64_MAX, INT64_MAX);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, OUTCALL_QUEUE_WAIT_MAX_S);
    tick_to_lost(test, 2, INT64_MAX, 36);
}

static void t_a_stored_go_with_a_deadline_at_int64_min_ends_at_the_next_tick(ctest_t *test) {
    open_started(test);
    fold_want(test, 3, 1);
    fold_go(test, 3, INT64_MIN, outcall_bench_t0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, OUTCALL_QUEUE_WAIT_MAX_S);
    tick_to_lost(test, 3, INT64_MIN + 1, 36);
}

static void t_a_stored_go_of_unknown_time_ends_35_seconds_after_the_next_known_tick(ctest_t *test) {
    open_started(test);
    fold_want(test, 4, 1);
    fold_go(test, 4, INT64_MAX, INT64_MIN);
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MIN, 0), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, OUTCALL_QUEUE_WAIT_MAX_S);
    tick_to_lost(test, 4, outcall_bench_t0, 35);
}

static void t_a_tick_at_int64_max_ends_every_wait_and_sends_nothing(ctest_t *test) {
    outcall_go sent;
    open_started(test);
    CHECK(test, outcall_bench_send(5, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_I64(test, outcall_bench_want(6, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(7, 2), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MIN, 0), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MAX, UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    sent = outcall_bench_go_at(0);
    CHECK_EQ_U64(test, sent.call, 7);
    CHECK_EQ_I64(test, sent.start_by_us, INT64_MAX);
    CHECK_EQ_I64(test, sent.deadline_us, INT64_MAX);
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MAX, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 6);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 2);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static outcall_go go_at_time(ctest_t *test, uint32_t call, uint32_t budget_ms, int64_t time_us) {
    outcall_want want = outcall_bench_want_of(call, 1, budget_ms, 1);
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(time_us, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, budget_ms == 0u ? 30u : 35u);
    return outcall_bench_go_at(0);
}

static void t_a_tick_at_the_last_time_a_go_fits_sends_it(ctest_t *test) {
    outcall_go sent = go_at_time(test, 8, 0, go_fits_until);
    CHECK_EQ_U64(test, sent.call, 8);
    CHECK_EQ_I64(test, sent.start_by_us, go_fits_until + 5 * second);
    CHECK_EQ_I64(test, sent.deadline_us, go_fits_until + 15 * second);
    sent = go_at_time(test, 8, OUTCALL_BUDGET_MAX_MS, go_fits_until);
    CHECK_EQ_I64(test, sent.deadline_us, INT64_MAX);
    sent = go_at_time(test, 8, OUTCALL_BUDGET_MAX_MS, go_fits_until + 1);
    CHECK_EQ_I64(test, sent.start_by_us, go_fits_until + 1 + 5 * second);
    CHECK_EQ_I64(test, sent.deadline_us, INT64_MAX);
    sent = go_at_time(test, 8, 0, INT64_MAX);
    CHECK_EQ_I64(test, sent.start_by_us, INT64_MAX);
    CHECK_EQ_I64(test, sent.deadline_us, INT64_MAX);
}

static void t_a_tick_at_the_earliest_known_time_sends(ctest_t *test) {
    outcall_go sent = go_at_time(test, 9, 0, INT64_MIN + 1);
    CHECK_EQ_I64(test, sent.start_by_us, INT64_MIN + 1 + 5 * second);
    tick_to_lost(test, 9, INT64_MIN + 1, 31);
}

static void t_stored_wants_at_extreme_call_numbers_get_their_done(ctest_t *test) {
    open_started(test);
    fold_want(test, 0, 1);
    fold_want(test, UINT32_MAX, 2);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, go_call(0), 0);
    CHECK_EQ_U64(test, go_call(1), UINT32_MAX);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].want.budget_ms, UINT32_MAX);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, done_call(0), 0);
    CHECK_EQ_U64(test, done_call(1), UINT32_MAX);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_stored_go_for_no_want_only_counts_a_stray(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(10, 1), EVTEST_OK);
    memcpy(&before, outcall_bench_calls(), sizeof before);
    fold_go(test, 11, outcall_bench_t0, outcall_bench_t0);
    before.strays = 1;
    CHECK_EQ_MEM(test, outcall_bench_calls(), sizeof before, &before, sizeof before);
}

static void t_a_stored_go_for_a_service_in_flight_still_holds_its_want(ctest_t *test) {
    uint64_t first;
    open_started(test);
    first = outcall_bench_send(12, 1, outcall_bench_t0);
    CHECK_EQ_I64(test, outcall_bench_want(13, 1), EVTEST_OK);
    fold_go(test, 13, outcall_bench_t0 + 15 * second, outcall_bench_t0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[1].phase, OUTCALL_PHASE_FLYING);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 2);
    CHECK(test, first != 0u);
    CHECK_EQ_U64(test, outcall_bench_gos(13), 0);
}

static void t_stored_results_at_extreme_go_seqs_are_strays(ctest_t *test) {
    outcall_result result = outcall_bench_result_of(0, UINT8_MAX, UINT8_MAX, UINT16_MAX);
    open_started(test);
    CHECK(test, outcall_bench_send(14, 1, outcall_bench_t0) != 0u);
    result.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_RESULT, &result, sizeof result, INT64_MAX), EVTEST_OK);
    result.go_seq = UINT64_MAX;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_RESULT, &result, sizeof result, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->strays, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_FLYING);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 0);
}

static void t_a_stored_huge_retry_after_holds_the_service_for_the_cap(ctest_t *test) {
    outcall_result result;
    outcall_done done;
    open_started(test);
    CHECK(test, outcall_bench_send(15, 1, outcall_bench_t0) != 0u);
    result = outcall_bench_result_of(outcall_bench_go_seq(15), UINT8_MAX, UINT8_MAX, UINT16_MAX);
    result.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_RESULT, &result, sizeof result, INT64_MIN), EVTEST_OK);
    done = outcall_bench_done_at(0);
    CHECK_EQ_U64(test, done.retry_after_s, OUTCALL_RETRY_AFTER_MAX);
    done.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_DONE, &done, sizeof done, INT64_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, OUTCALL_QUEUE_HOLD_MAX_S);
    CHECK_EQ_I64(test, outcall_bench_tick(go_fits_until + 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(16, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, OUTCALL_QUEUE_HOLD_MAX_S - 2u), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MIN + 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 16);
}

static void t_stored_wants_past_the_queue_are_refused_and_counted(ctest_t *test) {
    open_started(test);
    for (uint32_t call = 1; call <= OUTCALL_QUEUE_SLOTS + 3u; call++) fold_want(test, call, 1);
    fold_want(test, 99, 0);
    fold_want(test, 98, UINT16_MAX);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, outcall_bench_calls()->refused, 5);
    CHECK_EQ_I64(test, outcall_bench_want(100, 2), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LIMITED);
}

static void t_a_stored_start_at_the_top_is_carried_into_the_go(ctest_t *test) {
    ev_started started = {.starts = UINT64_MAX};
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_fold(EV_KIND_STARTED, &started, sizeof started, INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(17, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).starts, UINT64_MAX);
}

CTEST_SUITE("outcall_stored",
            {"a_stored_go_with_a_deadline_near_int64_max_ends_35_s_after_it",
             t_a_stored_go_with_a_deadline_near_int64_max_ends_35_seconds_after_it},
            {"a_stored_go_with_a_deadline_at_int64_max_saturates", t_a_stored_go_with_a_deadline_at_int64_max_saturates},
            {"a_stored_go_with_a_deadline_at_int64_min_ends_at_the_next_tick",
             t_a_stored_go_with_a_deadline_at_int64_min_ends_at_the_next_tick},
            {"a_stored_go_of_unknown_time_ends_35_seconds_after_a_known_tick",
             t_a_stored_go_of_unknown_time_ends_35_seconds_after_the_next_known_tick},
            {"a_tick_at_int64_max_ends_every_wait_and_sends_nothing",
             t_a_tick_at_int64_max_ends_every_wait_and_sends_nothing},
            {"a_tick_at_the_last_time_a_go_fits_sends_it", t_a_tick_at_the_last_time_a_go_fits_sends_it},
            {"a_tick_at_the_earliest_known_time_sends", t_a_tick_at_the_earliest_known_time_sends},
            {"stored_wants_at_extreme_call_numbers_get_their_done",
             t_stored_wants_at_extreme_call_numbers_get_their_done},
            {"a_stored_go_for_no_want_only_counts_a_stray", t_a_stored_go_for_no_want_only_counts_a_stray},
            {"a_stored_go_for_a_service_in_flight_still_holds_its_want",
             t_a_stored_go_for_a_service_in_flight_still_holds_its_want},
            {"stored_results_at_extreme_go_seqs_are_strays", t_stored_results_at_extreme_go_seqs_are_strays},
            {"a_stored_huge_retry_after_holds_the_service_for_the_cap",
             t_a_stored_huge_retry_after_holds_the_service_for_the_cap},
            {"stored_wants_past_the_queue_are_refused_and_counted",
             t_stored_wants_past_the_queue_are_refused_and_counted},
            {"a_stored_start_at_the_top_is_carried_into_the_go", t_a_stored_start_at_the_top_is_carried_into_the_go})
