#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

static void t_probe(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, bench_add_event(1, BENCH_EVENT_START, BENCH_EVENT_END));
    CHECK(test, bench_seed_row(1, 1, "booth-1"));
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = 2, .party = 5}), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 2);
}

CTEST_SUITE("probe", {"probe", t_probe})
