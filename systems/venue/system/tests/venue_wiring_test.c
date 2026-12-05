#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/venue/system/tests/venue_bench.h"
#include "systems/venue/system/venue_system.h"

static venue_bench bench;

static void t_a_one_system_build_passes_in_bench_mode(ctest_t *test) {
    venue_bench_describe(&bench);
    CHECK_EQ_U64(test, venue_bench_build(&bench, &bench.alone, EVWIRE_BENCH), EVPLAN_OK);
    CHECK(test, bench.plan.built);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_OK);
}

static void t_the_pair_with_front_builds_in_bench_mode(ctest_t *test) {
    venue_bench_describe(&bench);
    CHECK_EQ_U64(test, venue_bench_build(&bench, &bench.pair, EVWIRE_BENCH), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), 3);
    CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, VENUE_BENCH_VENUE), 35);
}

static void t_strict_wiring_first_asks_for_the_routes_of_the_application(ctest_t *test) {
    venue_bench_describe(&bench);
    CHECK(test, venue_bench_build(&bench, &bench.pair, EVWIRE_STRICT) != EVPLAN_OK);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_NO_SUBSCRIBER);
    CHECK_EQ_U64(test, bench.report.system, VENUE_BENCH_VENUE);
}

CTEST_SUITE("venue_wiring",
            {"a_one_system_build_passes_in_bench_mode", t_a_one_system_build_passes_in_bench_mode},
            {"the_pair_with_front_builds_in_bench_mode", t_the_pair_with_front_builds_in_bench_mode},
            {"strict_wiring_first_asks_for_the_routes_of_the_application", t_strict_wiring_first_asks_for_the_routes_of_the_application})
