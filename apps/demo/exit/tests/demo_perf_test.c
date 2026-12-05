#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "ctest/perf.h"
#include "apps/demo/exit/load/demo_load.h"

enum { PERF_TEST_ASKS = 1000, PERF_TEST_SEED = 1 };

static char input[PERF_TEST_ASKS * sizeof(demo_load_ask)];

static void t_demo_perf_is_repeatable(ctest_t *test) {
    size_t length = perf_gen(PERF_TEST_SEED, PERF_TEST_ASKS, input, sizeof input);
    uint64_t first;
    uint64_t second;
    CHECK_EQ_U64(test, length, sizeof input);
    first = perf_run(input, length);
    second = perf_run(input, length);
    CHECK(test, first != PERF_ERR);
    CHECK_EQ_U64(test, first, second);
}

CTEST_SUITE("demo_perf", {"demo_perf_is_repeatable", t_demo_perf_is_repeatable})
