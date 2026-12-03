#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;

static void open_with(ctest_t *test, uint32_t call, uint8_t attempts_max) {
    outcall_want want = outcall_bench_want_of(call, 1, 0, attempts_max);
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
}

static evtest_rc reply(uint32_t call, uint8_t outcome, uint8_t exchanged, uint32_t retry_after_s) {
    outcall_result result = outcall_bench_result_of(outcall_bench_go_seq(call), outcome, exchanged, 0);
    result.retry_after_s = retry_after_s;
    return outcall_bench_result(&result, outcall_bench_t0 + second);
}

static void t_a_failure_with_nothing_sent_is_repeated_while_attempts_remain(ctest_t *test) {
    open_with(test, 1, 3);
    for (uint8_t attempt = 2; attempt <= 3; attempt++) {
        CHECK_EQ_I64(test, reply(1, OUTCALL_OUTCOME_UNREACHABLE, 0, 0), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
        CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_FLYING);
        CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 1);
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + attempt * second, 0), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
        CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, attempt);
    }
    CHECK_EQ_I64(test, reply(1, OUTCALL_OUTCOME_UNREACHABLE, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).attempts, 3);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_dones(1), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_every_failure_with_nothing_sent_is_repeated(ctest_t *test) {
    for (uint8_t outcome = OUTCALL_OUTCOME_REFUSED; outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED; outcome++) {
        open_with(test, 2, 2);
        CHECK_EQ_I64(test, reply(2, outcome, 0, 0), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, 2);
    }
}

static void t_one_attempt_ends_at_the_first_failure(ctest_t *test) {
    open_with(test, 3, 1);
    CHECK_EQ_I64(test, reply(3, OUTCALL_OUTCOME_TIMEOUT, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).attempts, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_gos(3), 1);
}

static void check_never_repeated(ctest_t *test, uint8_t outcome, uint8_t exchanged) {
    open_with(test, 4, OUTCALL_ATTEMPTS_MAX);
    CHECK_EQ_I64(test, reply(4, outcome, exchanged, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, outcome);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_gos(4), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_failure_after_the_request_left_is_never_repeated(ctest_t *test) {
    for (uint8_t outcome = OUTCALL_OUTCOME_REFUSED; outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED; outcome++) {
        check_never_repeated(test, outcome, 1);
    }
}

static void t_ok_unknown_and_lost_are_never_repeated_even_with_nothing_sent(ctest_t *test) {
    check_never_repeated(test, OUTCALL_OUTCOME_OK, 0);
    check_never_repeated(test, OUTCALL_OUTCOME_UNKNOWN, 0);
    check_never_repeated(test, OUTCALL_OUTCOME_LOST, 0);
}

static void t_a_failure_marked_past_sent_is_never_repeated(ctest_t *test) {
    outcall_result result;
    open_with(test, 5, OUTCALL_ATTEMPTS_MAX);
    result = outcall_bench_result_of(outcall_bench_go_seq(5), OUTCALL_OUTCOME_UNREACHABLE, 2, 0);
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_RESULT, &result, sizeof result, outcall_bench_t0),
                 EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_gos(5), 1);
}

static void check_back_off(ctest_t *test, uint32_t retry_after_s, uint32_t held_s) {
    int64_t first_tick = outcall_bench_t0 + 3 * second;
    open_with(test, 6, 1);
    CHECK_EQ_I64(test, reply(6, OUTCALL_OUTCOME_LIMITED, 1, retry_after_s), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).retry_after_s, held_s);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, held_s);
    CHECK_EQ_I64(test, outcall_bench_want(7, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(8, 2), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(first_tick, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), held_s == 0u ? 2u : 1u);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).service, held_s == 0u ? 1u : 2u);
    if (held_s == 0u) return;
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, held_s);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].fresh, 0);
    if (held_s > 1u) {
        CHECK_EQ_I64(test, outcall_bench_tick(first_tick + (int64_t)(held_s - 1u) * second, held_s - 2u), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    }
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(first_tick + (int64_t)held_s * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 7);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 0);
}

static void t_retry_after_holds_the_service_from_the_first_tick_after_the_result(ctest_t *test) {
    check_back_off(test, 60, 60);
}

static void t_retry_after_at_the_cap_is_honoured(ctest_t *test) {
    check_back_off(test, OUTCALL_RETRY_AFTER_MAX, OUTCALL_RETRY_AFTER_MAX);
}

static void t_retry_after_one_past_the_cap_is_the_cap(ctest_t *test) {
    check_back_off(test, OUTCALL_RETRY_AFTER_MAX + 1u, OUTCALL_RETRY_AFTER_MAX);
}

static void t_retry_after_huge_is_the_cap(ctest_t *test) {
    check_back_off(test, UINT32_MAX, OUTCALL_RETRY_AFTER_MAX);
}

static void t_retry_after_zero_absent_or_not_a_number_holds_nothing(ctest_t *test) {
    check_back_off(test, 0, 0);
}

static void t_retry_after_of_one_second_holds_one_second(ctest_t *test) {
    check_back_off(test, 1, 1);
}

static void tick_each_second(ctest_t *test, int64_t from_us, uint32_t ticks) {
    for (uint32_t tick = 0; tick < ticks; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(from_us + (int64_t)tick * second, 0), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    }
}

static void t_a_repeat_waits_for_its_retry_after(ctest_t *test) {
    open_with(test, 9, 2);
    CHECK_EQ_I64(test, reply(9, OUTCALL_OUTCOME_LIMITED, 0, 5), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].hold_s, 5);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 0);
    tick_each_second(test, outcall_bench_t0 + 2 * second, 5);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].hold_s, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 7 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 0);
}

static void fold_shorter_hold(ctest_t *test, uint32_t retry_after_s) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.service = 1;
    done.outcome = OUTCALL_OUTCOME_LIMITED;
    done.retry_after_s = retry_after_s;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_DONE, &done, sizeof done, outcall_bench_t0), EVTEST_OK);
}

static void t_a_back_off_never_moves_to_an_earlier_time(ctest_t *test) {
    open_with(test, 10, 1);
    CHECK_EQ_I64(test, reply(10, OUTCALL_OUTCOME_LIMITED, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(11, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 - 1000 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 99);
    fold_shorter_hold(test, 5);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 99);
    tick_each_second(test, outcall_bench_t0 - 999 * second, 98);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 102 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 11);
}

static void t_a_start_clears_every_service_hold(ctest_t *test) {
    open_with(test, 12, 1);
    CHECK_EQ_I64(test, reply(12, OUTCALL_OUTCOME_LIMITED, 1, 30), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 30);
    CHECK_EQ_I64(test, outcall_bench_want(13, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + 2 * second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].fresh, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 3 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 13);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).starts, 2);
}

static void t_a_tick_of_unknown_time_starts_no_back_off(ctest_t *test) {
    open_with(test, 14, 1);
    CHECK_EQ_I64(test, reply(14, OUTCALL_OUTCOME_LIMITED, 1, 10), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(15, 1), EVTEST_OK);
    tick_each_second(test, INT64_MIN, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 10);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].fresh, 0);
    for (uint32_t tick = 0; tick < 20; tick++) CHECK_EQ_I64(test, outcall_bench_tick(INT64_MIN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].hold_left_s, 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 500 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 15);
}

static void t_a_reply_to_a_go_marked_for_repeat_is_a_stray(ctest_t *test) {
    uint64_t first_go;
    outcall_result again;
    open_with(test, 16, 2);
    first_go = outcall_bench_go_seq(16);
    CHECK_EQ_I64(test, reply(16, OUTCALL_OUTCOME_UNREACHABLE, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 1);
    CHECK_EQ_I64(test, outcall_bench_want(17, 1), EVTEST_OK);
    again = outcall_bench_result_of(first_go, OUTCALL_OUTCOME_OK, 1, 200);
    CHECK_EQ_I64(test, outcall_bench_result(&again, outcall_bench_t0 + 2 * second), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    again.go_seq = 0;
    CHECK_EQ_I64(test, outcall_bench_result(&again, outcall_bench_t0 + 2 * second), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->strays, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 3 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 16);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, 2);
    CHECK_EQ_U64(test, outcall_bench_dones(16), 0);
    CHECK_EQ_U64(test, outcall_bench_dones(17), 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

CTEST_SUITE("outcall_repeat",
            {"a_failure_with_nothing_sent_is_repeated_while_attempts_remain",
             t_a_failure_with_nothing_sent_is_repeated_while_attempts_remain},
            {"every_failure_with_nothing_sent_is_repeated", t_every_failure_with_nothing_sent_is_repeated},
            {"one_attempt_ends_at_the_first_failure", t_one_attempt_ends_at_the_first_failure},
            {"a_failure_after_the_request_left_is_never_repeated", t_a_failure_after_the_request_left_is_never_repeated},
            {"ok_unknown_and_lost_are_never_repeated_even_with_nothing_sent",
             t_ok_unknown_and_lost_are_never_repeated_even_with_nothing_sent},
            {"a_failure_marked_past_sent_is_never_repeated", t_a_failure_marked_past_sent_is_never_repeated},
            {"retry_after_holds_the_service_from_the_first_tick_after_it",
             t_retry_after_holds_the_service_from_the_first_tick_after_the_result},
            {"retry_after_at_the_cap_is_honoured", t_retry_after_at_the_cap_is_honoured},
            {"retry_after_one_past_the_cap_is_the_cap", t_retry_after_one_past_the_cap_is_the_cap},
            {"retry_after_huge_is_the_cap", t_retry_after_huge_is_the_cap},
            {"retry_after_zero_absent_or_not_a_number_holds_nothing",
             t_retry_after_zero_absent_or_not_a_number_holds_nothing},
            {"retry_after_of_one_second_holds_one_second", t_retry_after_of_one_second_holds_one_second},
            {"a_repeat_waits_for_its_retry_after", t_a_repeat_waits_for_its_retry_after},
            {"a_back_off_never_moves_to_an_earlier_time", t_a_back_off_never_moves_to_an_earlier_time},
            {"a_start_clears_every_service_hold", t_a_start_clears_every_service_hold},
            {"a_tick_of_unknown_time_starts_no_back_off", t_a_tick_of_unknown_time_starts_no_back_off},
            {"a_reply_to_a_go_marked_for_repeat_is_a_stray", t_a_reply_to_a_go_marked_for_repeat_is_a_stray})
