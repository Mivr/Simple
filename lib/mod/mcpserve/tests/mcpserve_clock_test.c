#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char member_email[] = "member@example.test";
static const int64_t hour = 3600 * (int64_t)BENCH_SECOND;

static void open_three(ctest_t *test) {
    bench_http sent = mcpserve_bench_call(71, member_email, ping_body);
    bench_http other = mcpserve_bench_call(72, member_email, ping_body);
    bench_http parked = mcpserve_bench_call(73, "stranger@example.test", ping_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&sent), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&other), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&parked), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 3);
}

static void check_left(ctest_t *test, uint32_t left, uint8_t fresh) {
    for (uint64_t conn = 71; conn <= 73; conn++) {
        const mcpserve_call *call = bench_call_of(conn);
        CHECK(test, call != NULL);
        if (call == NULL) return;
        CHECK_EQ_U64(test, call->left_s, left);
        CHECK_EQ_U64(test, call->fresh, fresh);
    }
}

static void ticks_from(ctest_t *test, int64_t start_us, int64_t step_us, uint32_t count) {
    for (uint32_t tick = 0; tick < count; tick++) {
        CHECK_EQ_I64(test, mcpserve_bench_tick(0, start_us + (int64_t)tick * step_us), EVTEST_OK);
    }
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    open_three(test);
    check_left(test, MCPSERVE_WAIT_S, 1);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 - hour), EVTEST_OK);
    check_left(test, MCPSERVE_WAIT_S, 0);
    ticks_from(test, bench_t0 - 2 * hour, -BENCH_SECOND, MCPSERVE_WAIT_S - 1u);
    check_left(test, 1, 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 - 3 * hour), EVTEST_OK);
    check_left(test, 0, 0);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    open_three(test);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + 24 * hour), EVTEST_OK);
    check_left(test, MCPSERVE_WAIT_S, 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + 48 * hour), EVTEST_OK);
    check_left(test, MCPSERVE_WAIT_S - 1u, 0);
    ticks_from(test, bench_t0 + 49 * hour, hour, MCPSERVE_WAIT_S - 2u);
    check_left(test, 1, 0);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    open_three(test);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    check_left(test, MCPSERVE_WAIT_S, 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(3600, bench_t0 + hour), EVTEST_OK);
    check_left(test, 0, 0);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static void t_a_stall_of_the_largest_count_saturates(ctest_t *test) {
    open_three(test);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, mcpserve_bench_tick(98, bench_t0 + 2 * BENCH_SECOND), EVTEST_OK);
    check_left(test, 1, 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(UINT32_MAX, bench_t0 + 3 * BENCH_SECOND), EVTEST_OK);
    check_left(test, 0, 0);
}

static void t_a_count_set_between_ticks_starts_at_the_next(ctest_t *test) {
    open_three(test);
    CHECK_EQ_I64(test, mcpserve_bench_tick(5000, bench_t0 + BENCH_SECOND), EVTEST_OK);
    check_left(test, MCPSERVE_WAIT_S, 0);
}

static void t_a_tick_of_unknown_time_counts(ctest_t *test) {
    open_three(test);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, mcpserve_bench_tick(4, INT64_MIN), EVTEST_OK);
    check_left(test, MCPSERVE_WAIT_S - 5u, 0);
}

CTEST_SUITE("mcpserve_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick", t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_stall_of_the_largest_count_saturates", t_a_stall_of_the_largest_count_saturates},
            {"a_count_set_between_ticks_starts_at_the_next", t_a_count_set_between_ticks_starts_at_the_next},
            {"a_tick_of_unknown_time_counts", t_a_tick_of_unknown_time_counts})
