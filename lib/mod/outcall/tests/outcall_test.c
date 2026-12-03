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

static outcall_go go_at(ctest_t *test, uint32_t nth) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    CHECK(test, outcall_bench_nth(OUTCALL_BENCH_GO, nth, &sent, sizeof sent));
    return sent;
}

static outcall_answered answered_of(uint64_t go_seq, uint16_t status) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = status;
    answered.exchanged = 1;
    return answered;
}

static void t_a_want_alone_emits_nothing_until_a_tick(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_QUEUED);
}

static void t_a_want_goes_at_the_next_tick_with_its_times(ctest_t *test) {
    outcall_want want = outcall_bench_want_of(7, 1, 0, 1);
    outcall_go sent;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_REQUEST), 1);
    sent = go_at(test, 0);
    CHECK_EQ_U64(test, sent.starts, 1);
    CHECK_EQ_I64(test, sent.start_by_us, outcall_bench_t0 + 6 * second);
    CHECK_EQ_I64(test, sent.deadline_us, outcall_bench_t0 + 16 * second);
    CHECK_EQ_U64(test, sent.call, 7);
    CHECK_EQ_U64(test, sent.service, 1);
    CHECK_EQ_U64(test, sent.operation, want.operation);
    CHECK_EQ_U64(test, sent.budget_ms, 10000);
    CHECK_EQ_U64(test, sent.attempt, 1);
    CHECK_EQ_MEM(test, sent.arg, sizeof sent.arg, want.arg, sizeof want.arg);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_FLYING);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, 30);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_tick_of_unknown_time_sends_nothing(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(INT64_MIN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
}

static void t_an_answer_ends_the_call_with_one_done(ctest_t *test) {
    outcall_answered answered;
    outcall_done done;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    answered = answered_of(outcall_bench_go_seq(3), 200);
    answered.body_bytes = 0;
    CHECK_EQ_I64(test, outcall_bench_answered(&answered, outcall_bench_t0 + 2 * second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK(test, outcall_bench_nth(OUTCALL_BENCH_DONE, 0, &done, sizeof done));
    CHECK_EQ_U64(test, done.call, 3);
    CHECK_EQ_U64(test, done.service, 2);
    CHECK_EQ_U64(test, done.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.http_status, 200);
    CHECK_EQ_U64(test, done.attempts, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_dones(3), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_one_call_in_flight_per_service(ctest_t *test) {
    outcall_answered answered;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, go_at(test, 0).call, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    answered = answered_of(outcall_bench_go_seq(1), 200);
    CHECK_EQ_I64(test, outcall_bench_answered(&answered, outcall_bench_t0 + 3 * second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 4 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, go_at(test, 0).call, 2);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_second_service_is_not_held_by_the_first(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, go_at(test, 0).call, 3);
    CHECK_EQ_U64(test, go_at(test, 0).service, 2);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_every_free_service_goes_in_one_tick(ctest_t *test) {
    open_started(test);
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        CHECK_EQ_I64(test, outcall_bench_want(100u + service, service), EVTEST_OK);
    }
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), OUTCALL_QUEUE_SERVICES);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_REQUEST), OUTCALL_QUEUE_SERVICES);
    for (uint32_t nth = 0; nth < OUTCALL_QUEUE_SERVICES; nth++) CHECK_EQ_U64(test, go_at(test, nth).service, nth + 1u);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_wants_of_one_service_go_in_the_order_they_came(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(9, 3), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(4, 3), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(6, 3), EVTEST_OK);
    for (uint32_t round = 0; round < 3; round++) {
        uint32_t expected[] = {9, 4, 6};
        outcall_answered answered;
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + (int64_t)(round * 2u + 1u) * second, 0), EVTEST_OK);
        CHECK_EQ_U64(test, go_at(test, 0).call, expected[round]);
        answered = answered_of(outcall_bench_go_seq(expected[round]), 204);
        CHECK_EQ_I64(test, outcall_bench_answered(&answered, outcall_bench_t0 + (int64_t)(round * 2u + 2u) * second),
                     EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_dones(expected[round]), 1);
    }
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void check_budget(ctest_t *test, uint32_t asked, uint32_t budget_ms, uint32_t lost_left_s) {
    outcall_want want = outcall_bench_want_of(5, 1, asked, 1);
    outcall_go sent;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    sent = go_at(test, 0);
    CHECK_EQ_U64(test, sent.budget_ms, budget_ms);
    CHECK_EQ_I64(test, sent.start_by_us, outcall_bench_t0 + 5 * second);
    CHECK_EQ_I64(test, sent.deadline_us, sent.start_by_us + (int64_t)budget_ms * 1000);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, lost_left_s);
}

static void t_a_budget_of_zero_is_ten_seconds(ctest_t *test) {
    check_budget(test, 0, 10000, 30);
}

static void t_a_budget_of_one_millisecond_is_kept(ctest_t *test) {
    check_budget(test, 1, 1, 21);
}

static void t_a_budget_at_fifteen_seconds_is_kept(ctest_t *test) {
    check_budget(test, 15000, 15000, 35);
}

static void t_the_longest_wait_is_35_seconds_after_the_go(ctest_t *test) {
    check_budget(test, 15000, 15000, 35);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, OUTCALL_QUEUE_WAIT_MAX_S);
}

static void t_no_go_comes_from_a_want_a_result_or_an_answer(ctest_t *test) {
    outcall_answered answered;
    outcall_result result;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    answered = answered_of(outcall_bench_go_seq(1), 200);
    CHECK_EQ_I64(test, outcall_bench_answered(&answered, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_I64(test, outcall_bench_want(3, 2), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    result = outcall_bench_result_of(12345, OUTCALL_OUTCOME_OK, 1, 200);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 2);
    CHECK_EQ_U64(test, outcall_bench_book()->go_not_from_tick, 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

CTEST_SUITE("outcall", {"a_want_alone_emits_nothing_until_a_tick", t_a_want_alone_emits_nothing_until_a_tick},
            {"a_want_goes_at_the_next_tick_with_its_times", t_a_want_goes_at_the_next_tick_with_its_times},
            {"a_tick_of_unknown_time_sends_nothing", t_a_tick_of_unknown_time_sends_nothing},
            {"an_answer_ends_the_call_with_one_done", t_an_answer_ends_the_call_with_one_done},
            {"one_call_in_flight_per_service", t_one_call_in_flight_per_service},
            {"a_second_service_is_not_held_by_the_first", t_a_second_service_is_not_held_by_the_first},
            {"every_free_service_goes_in_one_tick", t_every_free_service_goes_in_one_tick},
            {"wants_of_one_service_go_in_the_order_they_came", t_wants_of_one_service_go_in_the_order_they_came},
            {"a_budget_of_zero_is_ten_seconds", t_a_budget_of_zero_is_ten_seconds},
            {"a_budget_of_one_millisecond_is_kept", t_a_budget_of_one_millisecond_is_kept},
            {"a_budget_at_fifteen_seconds_is_kept", t_a_budget_at_fifteen_seconds_is_kept},
            {"the_longest_wait_is_35_seconds_after_the_go", t_the_longest_wait_is_35_seconds_after_the_go},
            {"no_go_comes_from_a_want_a_result_or_an_answer", t_no_go_comes_from_a_want_a_result_or_an_answer})
