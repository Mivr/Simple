#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

static d1_sync_sync image;

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static uint32_t left(uint32_t count) {
    return state()->left_s[count];
}

static bool events_call(uint16_t page) {
    d1_arg_page arg = bench_page_arg(page, D1_PAGE_GAPS_OK);
    return bench_open_call(D1_OP_EVENTS, &arg);
}

static bool change_call(uint16_t operation, uint8_t rounds) {
    d1_arg_change arg = bench_change_arg(BENCH_CHANGE, rounds);
    return bench_open_call(operation, &arg);
}

static bool with_streak(uint8_t streak) {
    image = *state();
    image.streak = streak;
    return d1_sync_bench_preset(&image);
}

static void t_ok_resets_the_streak_and_marks_a_pull_configured(ctest_t *test) {
    d1_done_page done = bench_page_done(D1_DONE_ROWS, 3, 1);
    CHECK(test, d1_sync_bench_reset() && with_streak(4) && events_call(0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done));
    CHECK_EQ_U64(test, state()->streak, 0);
    CHECK_EQ_U64(test, state()->configured, 1);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_CALL), 0);
}

static void t_ok_of_a_check_does_not_mark_configured(ctest_t *test) {
    d1_done_change done = bench_change_done(D1_DONE_APPLIED, BENCH_CHANGE);
    CHECK(test, d1_sync_bench_reset() && change_call(D1_OP_CHECK, 0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done));
    CHECK_EQ_U64(test, state()->configured, 0);
}

static void t_a_refused_build_of_a_pull_means_not_configured(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && events_call(0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_REFUSED, 0, 0, NULL));
    CHECK_EQ_U64(test, state()->not_configured, 1);
    CHECK_EQ_U64(test, state()->stream[D1_SYNC_STREAM_EVENTS].going, 0);
    CHECK_EQ_U64(test, state()->streak, 0);
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), 0);
}

static void t_a_refused_build_of_a_check_drops_the_push_without_back_off(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && change_call(D1_OP_CHECK, 1));
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
    CHECK(test, bench_end(OUTCALL_OUTCOME_REFUSED, 0, 0, NULL));
    CHECK_EQ_U64(test, state()->push_change, 0);
    CHECK_EQ_U64(test, state()->push_rounds, 0);
    CHECK_EQ_U64(test, state()->not_configured, 0);
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), 0);
}

static void t_not_configured_is_handled_as_a_refused_build(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && events_call(0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_NOT_CONFIGURED, 0, 0, NULL));
    CHECK_EQ_U64(test, state()->not_configured, 1);
    CHECK_EQ_U64(test, state()->stream[D1_SYNC_STREAM_EVENTS].going, 0);
}

static void t_unauthorized_waits_fifteen_minutes_or_retry_after(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && events_call(0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_UNAUTHORIZED, 401, 0, NULL));
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_UNAUTHORIZED_WAIT_S);
    CHECK(test, events_call(0) && bench_end(OUTCALL_OUTCOME_UNAUTHORIZED, 403, 2000, NULL));
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), 2000);
}

static void t_limited_waits_at_least_six_minutes(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && events_call(0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_LIMITED, 429, 0, NULL));
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_LIMITED_WAIT_S);
    CHECK(test, with_streak(3) && events_call(0) && bench_end(OUTCALL_OUTCOME_LIMITED, 429, 0, NULL));
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), 480);
    CHECK(test, events_call(0) && bench_end(OUTCALL_OUTCOME_LIMITED, 429, 3600, NULL));
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_RETRY_AFTER_MAX_S);
}

static void t_other_outcomes_are_failures_that_abandon_the_pull(ctest_t *test) {
    static const uint8_t outcomes[] = {OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_BAD_ANSWER,
                                       OUTCALL_OUTCOME_TOO_LARGE, OUTCALL_OUTCOME_REFUSED, OUTCALL_OUTCOME_UNKNOWN,
                                       OUTCALL_OUTCOME_LOST};
    for (uint32_t index = 0; index < sizeof outcomes; index++) {
        CHECK(test, d1_sync_bench_reset() && events_call(1));
        CHECK(test, bench_end(outcomes[index], outcomes[index] == OUTCALL_OUTCOME_REFUSED ? 404 : 0, 0, NULL));
        CHECK_EQ_U64(test, state()->streak, 1);
        CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_RETRY_FIRST_S);
        CHECK_EQ_U64(test, state()->stream[D1_SYNC_STREAM_EVENTS].going, 0);
        CHECK_EQ_U64(test, left(D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_EVENTS), 0);
        CHECK_EQ_U64(test, state()->configured, 0);
    }
}

static void t_the_back_off_doubles_up_to_fifteen_minutes(ctest_t *test) {
    static const uint32_t waits[] = {60, 120, 240, 480, 900, 900, 900};
    CHECK(test, d1_sync_bench_reset());
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        CHECK(test, events_call(0) && bench_end(OUTCALL_OUTCOME_TIMEOUT, 0, 0, NULL));
        CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), waits[index]);
    }
    CHECK(test, with_streak(255) && events_call(0) && bench_end(OUTCALL_OUTCOME_TIMEOUT, 0, 0, NULL));
    CHECK_EQ_U64(test, state()->streak, 255);
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_RETRY_MAX_S);
}

static void t_retry_after_lengthens_a_failure_wait_up_to_an_hour(ctest_t *test) {
    d1_ended ended;
    CHECK(test, d1_sync_bench_reset() && events_call(0));
    CHECK(test, bench_end(OUTCALL_OUTCOME_UNREACHABLE, 503, 500, NULL));
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), 500);
    CHECK(test, events_call(0));
    ended = d1_sync_bench_ending(OUTCALL_OUTCOME_UNREACHABLE, 503, 60000, NULL);
    CHECK_EQ_I64(test, d1_sync_bench_fold(D1_ENDED, &ended, sizeof ended, true), EVTEST_OK);
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_RETRY_AFTER_MAX_S);
}

static void t_a_failed_write_goes_back_to_check_with_its_rounds(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && change_call(D1_OP_PUSH, 2));
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_PUSH);
    CHECK(test, bench_end(OUTCALL_OUTCOME_TIMEOUT, 0, 0, NULL));
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->push_rounds, 2);
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
    CHECK_EQ_U64(test, left(D1_SYNC_COUNT_RETRY), D1_SYNC_RETRY_FIRST_S);
}

static bool refused_apply_routed_back(void) {
    d1_done_change done = bench_change_done(D1_DONE_APPLIED, BENCH_CHANGE);
    ev_step_refused refusal = {.at_seq = 40, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .kind = OUTSIDE_FOREIGN_RESERVATIONS_APPLY, .origin_system = BENCH_SYSTEM};
    if (d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done) != EVTEST_OK || state()->push_change != 0) return false;
    refusal.origin_seq = bench_output_seq(OUTSIDE_FOREIGN_RESERVATIONS_APPLY);
    return d1_sync_bench_step(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, false) == EVTEST_OK &&
           d1_sync_bench_output_kind(0) == D1_UNSURE;
}

static void t_unknown_push_goes_to_check(ctest_t *test) {
    static const uint8_t outcomes[] = {OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST, OUTCALL_OUTCOME_TIMEOUT};
    for (uint32_t index = 0; index < sizeof outcomes; index++) {
        CHECK(test, d1_sync_bench_reset() && change_call(D1_OP_PUSH, 1));
        CHECK_EQ_I64(test, d1_sync_bench_answer(outcomes[index], NULL), EVTEST_OK);
        CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
        CHECK_EQ_U64(test, d1_sync_bench_output_kind(0), D1_ENDED);
        CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
        CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
        CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    }
    CHECK(test, d1_sync_bench_reset() && change_call(D1_OP_PUSH, 1) && refused_apply_routed_back());
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
    CHECK_EQ_U64(test, state()->push_rounds, 2);
}

CTEST_SUITE("d1_sync_end",
            {"ok_resets_the_streak_and_marks_a_pull_configured", t_ok_resets_the_streak_and_marks_a_pull_configured},
            {"ok_of_a_check_does_not_mark_configured", t_ok_of_a_check_does_not_mark_configured},
            {"a_refused_build_of_a_pull_means_not_configured", t_a_refused_build_of_a_pull_means_not_configured},
            {"a_refused_build_of_a_check_drops_the_push_without_back_off",
             t_a_refused_build_of_a_check_drops_the_push_without_back_off},
            {"not_configured_is_handled_as_a_refused_build", t_not_configured_is_handled_as_a_refused_build},
            {"unauthorized_waits_fifteen_minutes_or_retry_after", t_unauthorized_waits_fifteen_minutes_or_retry_after},
            {"limited_waits_at_least_six_minutes", t_limited_waits_at_least_six_minutes},
            {"other_outcomes_are_failures_that_abandon_the_pull", t_other_outcomes_are_failures_that_abandon_the_pull},
            {"the_back_off_doubles_up_to_fifteen_minutes", t_the_back_off_doubles_up_to_fifteen_minutes},
            {"retry_after_lengthens_a_failure_wait_up_to_an_hour",
             t_retry_after_lengthens_a_failure_wait_up_to_an_hour},
            {"a_failed_write_goes_back_to_check_with_its_rounds", t_a_failed_write_goes_back_to_check_with_its_rounds},
            {"unknown_push_goes_to_check", t_unknown_push_goes_to_check})
