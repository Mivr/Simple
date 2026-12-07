#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;
static const int64_t hour = 3600000000;

typedef struct count_seen {
    uint32_t lost_tick;
    uint32_t go_tick;
} count_seen;

static count_seen seen;

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
}

static outcall_result limited(uint64_t go_seq, uint8_t exchanged, uint32_t retry_after_s) {
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_LIMITED, exchanged, 429);
    result.retry_after_s = retry_after_s;
    return result;
}

static void open_lost_and_held(ctest_t *test) {
    outcall_result result;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 2);
    result = limited(outcall_bench_go_seq(2), 1, 10);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second / 2), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[1].hold_left_s, 10);
    CHECK_EQ_I64(test, outcall_bench_want(3, 2), EVTEST_OK);
    memset(&seen, 0, sizeof seen);
}

static void run_ticks(ctest_t *test, int64_t first_us, int64_t step_us, uint32_t most) {
    for (uint32_t tick = 1; tick <= most; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(first_us + (int64_t)(tick - 1u) * step_us, 0), EVTEST_OK);
        if (seen.lost_tick == 0u && outcall_bench_dones(1) > 0u) seen.lost_tick = tick;
        if (seen.go_tick == 0u && outcall_bench_gos(3) > 0u) seen.go_tick = tick;
    }
}

static void check_seen(ctest_t *test) {
    CHECK_EQ_U64(test, seen.lost_tick, 31);
    CHECK_EQ_U64(test, seen.go_tick, 11);
    CHECK_EQ_U64(test, outcall_bench_dones(1), 1);
    CHECK_EQ_U64(test, outcall_bench_book()->lines[0].last_outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    open_lost_and_held(test);
    run_ticks(test, outcall_bench_t0 - hour, second, 40);
    check_seen(test);
    open_lost_and_held(test);
    run_ticks(test, outcall_bench_t0 + second, -second, 40);
    check_seen(test);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    open_lost_and_held(test);
    run_ticks(test, outcall_bench_t0 + 24 * hour, second, 40);
    check_seen(test);
    open_lost_and_held(test);
    run_ticks(test, outcall_bench_t0 + second, hour, 40);
    check_seen(test);
    open_lost_and_held(test);
    run_ticks(test, INT64_MAX, 0, 40);
    check_seen(test);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    outcall_result result;
    open_started(test);
    for (uint16_t service = 1; service <= 3u; service++) CHECK_EQ_I64(test, outcall_bench_want(service, service), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    result = limited(outcall_bench_go_seq(3), 1, OUTCALL_QUEUE_HOLD_MAX_S);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(4, 3), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + hour, OUTCALL_QUEUE_HOLD_MAX_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 2);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_done_at(1).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 4);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[2].hold_left_s, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void fold_go(ctest_t *test, uint32_t call) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.call = call;
    sent.service = 1;
    sent.budget_ms = 10000;
    sent.attempt = 1;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_GO, &sent, sizeof sent, outcall_bench_t0), EVTEST_OK);
}

static void t_a_deadline_set_outside_a_tick_starts_at_the_next(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(5, 1), EVTEST_OK);
    fold_go(test, 5);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, 30);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 100 * second, 99), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, 30);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 129 * second, 28), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 130 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
}

static uint32_t ticks_until_go(ctest_t *test, uint32_t call, uint32_t missed_first) {
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, missed_first), EVTEST_OK);
    if (outcall_bench_count(OUTCALL_BENCH_GO) > 0u) return 1;
    for (uint32_t tick = 2; tick <= 10; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + (int64_t)(tick + 1u) * second, 0), EVTEST_OK);
        if (outcall_bench_count(OUTCALL_BENCH_GO) > 0u) return outcall_bench_go_at(0).call == call ? tick : 99u;
    }
    return 0;
}

static void t_a_hold_counts_from_the_next_tick(ctest_t *test) {
    outcall_result result;
    outcall_want want = outcall_bench_want_of(7, 1, 0, 2);
    open_started(test);
    CHECK(test, outcall_bench_send(6, 1, outcall_bench_t0) != 0u);
    result = limited(outcall_bench_go_seq(6), 1, 3);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->services[0].fresh, 1);
    CHECK_EQ_I64(test, outcall_bench_want(8, 1), EVTEST_OK);
    CHECK_EQ_U64(test, ticks_until_go(test, 8, 50), 4);
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0, 0), EVTEST_OK);
    result = limited(outcall_bench_go_seq(7), 0, 3);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].hold_s, 3);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].fresh, 1);
    CHECK_EQ_U64(test, ticks_until_go(test, 7, 50), 4);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, 2);
}

CTEST_SUITE("outcall_count",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick",
             t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_deadline_set_outside_a_tick_starts_at_the_next", t_a_deadline_set_outside_a_tick_starts_at_the_next},
            {"a_hold_counts_from_the_next_tick", t_a_hold_counts_from_the_next_tick})
