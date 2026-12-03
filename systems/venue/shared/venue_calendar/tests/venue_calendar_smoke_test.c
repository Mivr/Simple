#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

static void t_one_event(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, bench_add_event(7, 1000, 4600));
    CHECK_EQ_U64(test, bench_calendar()->event_count, 1);
}

CTEST_SUITE("smoke", {"one_event", t_one_event})
