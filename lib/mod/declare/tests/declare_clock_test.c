#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { WAIT_TICKS = 60, TOOLS = 3, HOUR_S = 3600 };

static void tick_by(ctest_t *test, uint32_t count, int64_t step_us) {
    for (uint32_t tick = 0; tick < count; tick++) {
        CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + step_us), EVTEST_OK);
        CHECK_EQ_U64(test, declare_bench_outputs(), 0);
    }
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    tick_by(test, 30, BENCH_SECOND);
    tick_by(test, 29, -(int64_t)HOUR_S * BENCH_SECOND);
    tick_by(test, 1, -BENCH_SECOND);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() - BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    tick_by(test, WAIT_TICKS, (int64_t)HOUR_S * BENCH_SECOND);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 1);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + (int64_t)HOUR_S * BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    tick_by(test, 1, BENCH_SECOND);
    CHECK_EQ_I64(test, declare_bench_tick(86400, bench_time() + 86400 * (int64_t)BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_the_first_tick_after_sending_only_starts_the_count(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, declare_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, WAIT_TICKS);
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_tick_of_unknown_time_still_counts(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    for (uint32_t tick = 0; tick < WAIT_TICKS; tick++) {
        CHECK_EQ_I64(test, declare_bench_tick(0, INT64_MIN), EVTEST_OK);
        CHECK_EQ_U64(test, declare_bench_outputs(), 0);
    }
    CHECK_EQ_I64(test, declare_bench_tick(0, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_missed_count_ends_a_wait_at_the_tick_that_covers_it(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    tick_by(test, 1, BENCH_SECOND);
    CHECK_EQ_I64(test, declare_bench_tick(WAIT_TICKS - 2u, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, declare_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 1);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_count_stays_at_zero_when_ticks_pass_it(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    tick_by(test, 1, BENCH_SECOND);
    bench_refuse(true);
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 0);
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 0);
}

CTEST_SUITE("declare_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick", t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"the_first_tick_after_sending_only_starts_the_count", t_the_first_tick_after_sending_only_starts_the_count},
            {"a_tick_of_unknown_time_still_counts", t_a_tick_of_unknown_time_still_counts},
            {"a_missed_count_ends_a_wait_at_the_tick_that_covers_it", t_a_missed_count_ends_a_wait_at_the_tick_that_covers_it},
            {"a_count_stays_at_zero_when_ticks_pass_it", t_a_count_stays_at_zero_when_ticks_pass_it})
