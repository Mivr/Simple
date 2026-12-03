#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;
static outcall_calls before;

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
}

static bool nothing_out(void) {
    return evtest_output_count(&outcall_bench_kit()->bench) == 0u;
}

static void check_only_done(ctest_t *test, uint32_t call, uint8_t outcome) {
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).call, call);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, outcome);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).attempts, 1);
}

static void tick_many(ctest_t *test, int64_t from_s, int64_t to_s) {
    for (int64_t elapsed = from_s; elapsed <= to_s; elapsed++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + elapsed * second, 0), EVTEST_OK);
    }
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(1, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_I64(test, outcall_bench_want(2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second), EVTEST_OK);
    check_only_done(test, 1, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].want.call, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_QUEUED);
    CHECK_EQ_U64(test, outcall_bench_calls()->starts, 2);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 2);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).starts, 2);
    CHECK_EQ_U64(test, outcall_bench_gos(1), 1);
    CHECK_EQ_U64(test, outcall_bench_dones(1), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_queued_want_survives_a_restart_and_goes_at_the_next_tick(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(3, 4), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_start(3, INT64_MIN), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 3);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).starts, 3);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_every_call_in_flight_is_unknown_at_a_restart(ctest_t *test) {
    open_started(test);
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        CHECK_EQ_I64(test, outcall_bench_want(20u + service, service), EVTEST_OK);
    }
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), OUTCALL_QUEUE_SERVICES);
    for (uint32_t nth = 0; nth < OUTCALL_QUEUE_SERVICES; nth++) {
        CHECK_EQ_U64(test, outcall_bench_done_at(nth).call, 21u + nth);
        CHECK_EQ_U64(test, outcall_bench_done_at(nth).outcome, OUTCALL_OUTCOME_UNKNOWN);
    }
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_restart_with_nothing_in_flight_emits_nothing(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_U64(test, outcall_bench_calls()->starts, 2);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(4, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, 30);
    for (int64_t elapsed = 1; elapsed <= 30; elapsed++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + elapsed * second, 0), EVTEST_OK);
        CHECK(test, nothing_out());
    }
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 31 * second, 0), EVTEST_OK);
    check_only_done(test, 4, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_wait_on_the_longest_budget_ends_35_ticks_after_the_go(ctest_t *test) {
    outcall_want want = outcall_bench_want_of(5, 1, OUTCALL_BUDGET_MAX_MS, 1);
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    for (int64_t elapsed = 1; elapsed <= 35; elapsed++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + elapsed * second, 0), EVTEST_OK);
        CHECK(test, nothing_out());
    }
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 36 * second, 0), EVTEST_OK);
    check_only_done(test, 5, OUTCALL_OUTCOME_LOST);
}

static void t_a_stall_of_an_hour_ends_the_wait_at_the_first_tick_after_it(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(6, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 3601 * second, 3599), EVTEST_OK);
    check_only_done(test, 6, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_tick_missing_the_most_seconds_is_judged_by_its_time(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(7, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, UINT32_MAX), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 30 * second, UINT32_MAX), EVTEST_OK);
    check_only_done(test, 7, OUTCALL_OUTCOME_LOST);
}

static void t_a_tick_whose_time_went_back_does_not_end_the_wait(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(8, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 - 3600 * second, 0), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MIN, 0), EVTEST_OK);
    CHECK(test, nothing_out());
    for (int64_t tick = 3; tick <= 30; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 30 * second - tick * second, 0), EVTEST_OK);
        CHECK(test, nothing_out());
    }
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 - 7200 * second, 0), EVTEST_OK);
    check_only_done(test, 8, OUTCALL_OUTCOME_LOST);
}

static void answer_late(ctest_t *test, uint64_t go_seq, uint8_t driver_outcome, uint8_t exchanged) {
    outcall_answered answered = outcall_bench_answered_of(go_seq, driver_outcome, 200);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_UNREACHABLE, exchanged, 0);
    memcpy(&before, outcall_bench_calls(), sizeof before);
    answered.exchanged = exchanged;
    CHECK_EQ_I64(test, outcall_bench_answered(&answered, outcall_bench_t0 + 40 * second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + 41 * second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
    before.strays += 2u;
    CHECK_EQ_MEM(test, outcall_bench_calls(), sizeof before, &before, sizeof before);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    uint64_t go_seq;
    open_started(test);
    go_seq = outcall_bench_send(9, 1, outcall_bench_t0);
    tick_many(test, 1, 30);
    CHECK_EQ_U64(test, outcall_bench_dones(9), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 31 * second, 0), EVTEST_OK);
    check_only_done(test, 9, OUTCALL_OUTCOME_LOST);
    answer_late(test, go_seq, 0, 1);
    answer_late(test, go_seq, 1, 0);
    CHECK_EQ_U64(test, outcall_bench_dones(9), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_an_answer_after_a_restart_changes_nothing(ctest_t *test) {
    uint64_t go_seq;
    open_started(test);
    go_seq = outcall_bench_send(10, 1, outcall_bench_t0);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second), EVTEST_OK);
    check_only_done(test, 10, OUTCALL_OUTCOME_UNKNOWN);
    answer_late(test, go_seq, 9, 1);
    answer_late(test, go_seq, 0, 1);
    answer_late(test, go_seq, 3, 0);
    CHECK_EQ_U64(test, outcall_bench_dones(10), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_call_ended_unknown_is_never_sent_again(ctest_t *test) {
    outcall_want want = outcall_bench_want_of(11, 2, 0, OUTCALL_ATTEMPTS_MAX);
    uint64_t go_seq;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    go_seq = outcall_bench_go_seq(11);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second), EVTEST_OK);
    answer_late(test, go_seq, 1, 0);
    tick_many(test, 2, 80);
    CHECK_EQ_I64(test, outcall_bench_start(3, outcall_bench_t0 + 90 * second), EVTEST_OK);
    tick_many(test, 91, 100);
    CHECK_EQ_U64(test, outcall_bench_gos(11), 1);
    CHECK_EQ_U64(test, outcall_bench_book()->lines[0].requests, 1);
    CHECK_EQ_U64(test, outcall_bench_dones(11), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_call_ended_lost_is_never_sent_again(ctest_t *test) {
    outcall_want want = outcall_bench_want_of(12, 2, 0, OUTCALL_ATTEMPTS_MAX);
    uint64_t go_seq;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    go_seq = outcall_bench_go_seq(12);
    tick_many(test, 1, 30);
    CHECK_EQ_U64(test, outcall_bench_dones(12), 0);
    tick_many(test, 31, 31);
    CHECK_EQ_U64(test, outcall_bench_dones(12), 1);
    answer_late(test, go_seq, 7, 0);
    tick_many(test, 42, 80);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + 90 * second), EVTEST_OK);
    tick_many(test, 91, 100);
    CHECK_EQ_U64(test, outcall_bench_gos(12), 1);
    CHECK_EQ_U64(test, outcall_bench_book()->lines[0].requests, 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

CTEST_SUITE("outcall_wait", {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_queued_want_survives_a_restart_and_goes_at_the_next_tick",
             t_a_queued_want_survives_a_restart_and_goes_at_the_next_tick},
            {"every_call_in_flight_is_unknown_at_a_restart", t_every_call_in_flight_is_unknown_at_a_restart},
            {"a_restart_with_nothing_in_flight_emits_nothing", t_a_restart_with_nothing_in_flight_emits_nothing},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"a_wait_on_the_longest_budget_ends_35_ticks_after_the_go",
             t_a_wait_on_the_longest_budget_ends_35_ticks_after_the_go},
            {"a_stall_of_an_hour_ends_the_wait_at_the_first_tick_after_it",
             t_a_stall_of_an_hour_ends_the_wait_at_the_first_tick_after_it},
            {"a_tick_missing_the_most_seconds_is_judged_by_its_time",
             t_a_tick_missing_the_most_seconds_is_judged_by_its_time},
            {"a_tick_whose_time_went_back_does_not_end_the_wait", t_a_tick_whose_time_went_back_does_not_end_the_wait},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"an_answer_after_a_restart_changes_nothing", t_an_answer_after_a_restart_changes_nothing},
            {"a_call_ended_unknown_is_never_sent_again", t_a_call_ended_unknown_is_never_sent_again},
            {"a_call_ended_lost_is_never_sent_again", t_a_call_ended_lost_is_never_sent_again})
