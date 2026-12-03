#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;
static const int64_t hour = 3600000000;

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
}

static uint32_t ticks_until_done(ctest_t *test, uint32_t call, int64_t from_us, uint32_t most) {
    for (uint32_t tick = 1; tick <= most; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(from_us + (int64_t)tick * second, 0), EVTEST_OK);
        if (outcall_bench_dones(call) > 0u) return tick;
    }
    return 0;
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(1, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_U64(test, ticks_until_done(test, 1, outcall_bench_t0 - hour, 40), 31);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_dones(1), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

CTEST_SUITE("outcall_count",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline})
