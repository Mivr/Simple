#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

enum { HOUR_S = 3600 };

static void open_two(ctest_t *test) {
    bench_pending first = reply_bench_sent(121);
    bench_pending second = bench_parked(122);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&first), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_open_call(&second), EVTEST_OK);
}

static void tick_by(ctest_t *test, uint32_t count, int64_t step_us) {
    for (uint32_t tick = 0; tick < count; tick++) {
        CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + step_us), EVTEST_OK);
        CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    }
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    open_two(test);
    tick_by(test, 50, BENCH_SECOND);
    tick_by(test, 50, -(int64_t)HOUR_S * BENCH_SECOND);
    CHECK_EQ_U64(test, reply_bench_used(), 2);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() - BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
    CHECK_EQ_U64(test, reply_bench_used(), 0);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    open_two(test);
    tick_by(test, BENCH_WAIT_S, (int64_t)HOUR_S * BENCH_SECOND);
    CHECK_EQ_U64(test, reply_bench_used(), 2);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + (int64_t)HOUR_S * BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    open_two(test);
    tick_by(test, 1, BENCH_SECOND);
    CHECK_EQ_I64(test, reply_bench_tick(86400, reply_bench_time() + 86400 * (int64_t)BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
    CHECK_EQ_U64(test, reply_bench_used(), 0);
}

static void t_the_first_tick_after_opening_only_starts_the_count(ctest_t *test) {
    open_two(test);
    CHECK_EQ_I64(test, reply_bench_tick(UINT32_MAX, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_U64(test, reply_bench_used(), 2);
    CHECK_EQ_U64(test, reply_bench_call_of(121)->left_s, BENCH_WAIT_S);
    CHECK_EQ_I64(test, reply_bench_tick(UINT32_MAX, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
}

static void t_a_tick_of_unknown_time_still_counts(ctest_t *test) {
    open_two(test);
    for (uint32_t tick = 0; tick < BENCH_WAIT_S; tick++) {
        CHECK_EQ_I64(test, reply_bench_tick(0, INT64_MIN), EVTEST_OK);
        CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    }
    CHECK_EQ_I64(test, reply_bench_tick(0, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
}

static void t_a_missed_count_ends_a_wait_at_the_tick_that_covers_it(ctest_t *test) {
    open_two(test);
    tick_by(test, 1, BENCH_SECOND);
    CHECK_EQ_I64(test, reply_bench_tick(BENCH_WAIT_S - 2u, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_U64(test, reply_bench_call_of(121)->left_s, 1);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
}

CTEST_SUITE("reply_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick", t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"the_first_tick_after_opening_only_starts_the_count", t_the_first_tick_after_opening_only_starts_the_count},
            {"a_tick_of_unknown_time_still_counts", t_a_tick_of_unknown_time_still_counts},
            {"a_missed_count_ends_a_wait_at_the_tick_that_covers_it",
             t_a_missed_count_ends_a_wait_at_the_tick_that_covers_it})
