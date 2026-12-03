#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
}

static outcall_go go_for_stored_want(ctest_t *test, uint32_t budget_ms, uint8_t attempts_max) {
    outcall_want want = outcall_bench_want_of(1, 1, budget_ms, attempts_max);
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_WANT, &want, sizeof want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    return outcall_bench_go_at(0);
}

static uint32_t attempts_made(ctest_t *test, uint8_t attempts_max) {
    uint32_t made = 1;
    (void)go_for_stored_want(test, 0, attempts_max);
    for (int64_t elapsed = 1; elapsed < 20; elapsed++) {
        outcall_result result = outcall_bench_result_of(outcall_bench_go_seq(1), OUTCALL_OUTCOME_TIMEOUT, 0, 0);
        CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + elapsed * second), EVTEST_OK);
        if (outcall_bench_count(OUTCALL_BENCH_DONE) == 1u) {
            CHECK_EQ_U64(test, outcall_bench_done_at(0).attempts, made);
            return made;
        }
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + elapsed * second, 0), EVTEST_OK);
        made++;
    }
    return 0;
}

static void t_want_budget_at_its_top_is_sent(ctest_t *test) {
    CHECK_EQ_U64(test, go_for_stored_want(test, OUTCALL_BUDGET_MAX_MS, 1).budget_ms, OUTCALL_BUDGET_MAX_MS);
}

static void t_want_budget_one_past_its_top_is_sent_as_the_top(ctest_t *test) {
    outcall_go sent = go_for_stored_want(test, OUTCALL_BUDGET_MAX_MS + 1u, 1);
    CHECK_EQ_U64(test, sent.budget_ms, OUTCALL_BUDGET_MAX_MS);
    CHECK_EQ_I64(test, sent.deadline_us, sent.start_by_us + 15 * second);
    CHECK_EQ_U64(test, go_for_stored_want(test, UINT32_MAX, 1).budget_ms, OUTCALL_BUDGET_MAX_MS);
}

static void t_want_budget_at_its_bottom_is_the_default(ctest_t *test) {
    CHECK_EQ_U64(test, go_for_stored_want(test, 0, 1).budget_ms, 10000);
}

static void t_want_attempts_at_the_bottom_allow_one(ctest_t *test) {
    CHECK_EQ_U64(test, attempts_made(test, 1), 1);
}

static void t_want_attempts_one_below_the_bottom_allow_one(ctest_t *test) {
    CHECK_EQ_U64(test, attempts_made(test, 0), 1);
}

static void t_want_attempts_at_the_top_allow_eight(ctest_t *test) {
    CHECK_EQ_U64(test, attempts_made(test, OUTCALL_ATTEMPTS_MAX), OUTCALL_ATTEMPTS_MAX);
}

static void t_want_attempts_one_past_the_top_allow_eight(ctest_t *test) {
    CHECK_EQ_U64(test, attempts_made(test, OUTCALL_ATTEMPTS_MAX + 1u), OUTCALL_ATTEMPTS_MAX);
    CHECK_EQ_U64(test, attempts_made(test, UINT8_MAX), OUTCALL_ATTEMPTS_MAX);
}

static void fold_go(ctest_t *test, uint32_t budget_ms, uint8_t attempt, uint32_t lost_left_s) {
    outcall_want want = outcall_bench_want_of(2, 1, 0, 1);
    outcall_go sent;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    memset(&sent, 0, sizeof sent);
    sent.call = 2;
    sent.service = 1;
    sent.deadline_us = outcall_bench_t0 + 15 * second;
    sent.budget_ms = budget_ms;
    sent.attempt = attempt;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_GO, &sent, sizeof sent, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_FLYING);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].attempts, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, lost_left_s);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 1);
}

static void t_go_budget_and_attempt_at_and_past_their_edges_fold_alike(ctest_t *test) {
    fold_go(test, OUTCALL_BUDGET_MAX_MS, OUTCALL_ATTEMPTS_MAX, OUTCALL_QUEUE_WAIT_MAX_S);
    fold_go(test, OUTCALL_BUDGET_MAX_MS + 1u, OUTCALL_ATTEMPTS_MAX + 1u, OUTCALL_QUEUE_WAIT_MAX_S);
    fold_go(test, UINT32_MAX, UINT8_MAX, OUTCALL_QUEUE_WAIT_MAX_S);
    fold_go(test, 0, 1, 30);
    fold_go(test, 0, 0, 30);
}

static void step_result(ctest_t *test, uint16_t status, uint8_t outcome, uint8_t exchanged) {
    outcall_want want = outcall_bench_want_of(3, 1, 0, 2);
    outcall_result result;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    result = outcall_bench_result_of(outcall_bench_go_seq(3), outcome, exchanged, status);
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_RESULT, &result, sizeof result, outcall_bench_t0),
                 EVTEST_OK);
}

static void t_result_status_at_and_past_its_top(ctest_t *test) {
    step_result(test, OUTCALL_STATUS_MAX, OUTCALL_OUTCOME_OK, 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).http_status, OUTCALL_STATUS_MAX);
    step_result(test, OUTCALL_STATUS_MAX + 1u, OUTCALL_OUTCOME_OK, 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).http_status, 0);
    step_result(test, UINT16_MAX, OUTCALL_OUTCOME_OK, 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).http_status, 0);
}

static void t_result_outcome_at_and_past_its_top(ctest_t *test) {
    step_result(test, 200, OUTCALL_OUTCOME_MAX, 0);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    step_result(test, 200, OUTCALL_OUTCOME_MAX + 1u, 0);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static void t_result_exchanged_at_and_past_its_top_is_never_repeated(ctest_t *test) {
    step_result(test, 0, OUTCALL_OUTCOME_UNREACHABLE, 1);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    step_result(test, 0, OUTCALL_OUTCOME_UNREACHABLE, 2);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    step_result(test, 0, OUTCALL_OUTCOME_UNREACHABLE, 0);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
}

static void t_tick_missed_at_both_ends_changes_nothing(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(4, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 29 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
}

static void t_start_counts_at_both_ends_are_kept(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_start(UINT64_MAX, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->starts, UINT64_MAX);
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->starts, 1);
}

static void t_done_ranges_hold_for_every_extreme_input(ctest_t *test) {
    outcall_result result;
    step_result(test, UINT16_MAX, UINT8_MAX, UINT8_MAX);
    open_started(test);
    CHECK(test, outcall_bench_send(5, 1, outcall_bench_t0) != 0u);
    result = outcall_bench_result_of(outcall_bench_go_seq(5), UINT8_MAX, UINT8_MAX, UINT16_MAX);
    result.retry_after_s = UINT32_MAX;
    result.commands = UINT32_MAX;
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_RESULT, &result, sizeof result, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).retry_after_s, OUTCALL_RETRY_AFTER_MAX);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).commands, UINT32_MAX);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).attempts, 1);
}

CTEST_SUITE("outcall_range", {"want_budget_at_its_top_is_sent", t_want_budget_at_its_top_is_sent},
            {"want_budget_one_past_its_top_is_sent_as_the_top", t_want_budget_one_past_its_top_is_sent_as_the_top},
            {"want_budget_at_its_bottom_is_the_default", t_want_budget_at_its_bottom_is_the_default},
            {"want_attempts_at_the_bottom_allow_one", t_want_attempts_at_the_bottom_allow_one},
            {"want_attempts_one_below_the_bottom_allow_one", t_want_attempts_one_below_the_bottom_allow_one},
            {"want_attempts_at_the_top_allow_eight", t_want_attempts_at_the_top_allow_eight},
            {"want_attempts_one_past_the_top_allow_eight", t_want_attempts_one_past_the_top_allow_eight},
            {"go_budget_and_attempt_at_and_past_their_edges_fold_alike",
             t_go_budget_and_attempt_at_and_past_their_edges_fold_alike},
            {"result_status_at_and_past_its_top", t_result_status_at_and_past_its_top},
            {"result_outcome_at_and_past_its_top", t_result_outcome_at_and_past_its_top},
            {"result_exchanged_at_and_past_its_top_is_never_repeated",
             t_result_exchanged_at_and_past_its_top_is_never_repeated},
            {"tick_missed_at_both_ends_changes_nothing", t_tick_missed_at_both_ends_changes_nothing},
            {"start_counts_at_both_ends_are_kept", t_start_counts_at_both_ends_are_kept},
            {"done_ranges_hold_for_every_extreme_input", t_done_ranges_hold_for_every_extreme_input})
