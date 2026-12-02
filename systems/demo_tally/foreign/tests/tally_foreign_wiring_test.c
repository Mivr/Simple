#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/foreign/tests/tally_foreign_bench.h"

static tally_foreign_bench bench;

static void t_tally_with_the_foreign_catalog_passes_wiring_in_bench_mode(ctest_t *test) {
    evwire_report report;
    tally_foreign_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_foreign_bench_check(&bench.alone, EVWIRE_BENCH, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_tally_with_the_foreign_catalog_alone_is_not_owned_in_strict_mode(ctest_t *test) {
    evwire_report report;
    tally_foreign_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_foreign_bench_check(&bench.alone, EVWIRE_STRICT, &report), EVWIRE_FOREIGN);
    CHECK_EQ_U64(test, report.system, 0);
    CHECK_EQ_U64(test, report.kind, TALLY_FOREIGN_CALL_REQUEST_2);
    CHECK_EQ_U64(test, report.other, EVWIRE_NONE);
}

static void t_front_and_tally_with_routes_pass_wiring_in_bench_mode(ctest_t *test) {
    evwire_report report;
    tally_foreign_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_foreign_bench_check(&bench.pair, EVWIRE_BENCH, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_front_and_tally_with_routes_pass_wiring_in_strict_mode(ctest_t *test) {
    evwire_report report;
    tally_foreign_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_foreign_bench_check(&bench.pair, EVWIRE_STRICT, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

CTEST_SUITE("tally_foreign_wiring",
            {"tally_with_the_foreign_catalog_passes_wiring_in_bench_mode",
             t_tally_with_the_foreign_catalog_passes_wiring_in_bench_mode},
            {"tally_with_the_foreign_catalog_alone_is_not_owned_in_strict_mode",
             t_tally_with_the_foreign_catalog_alone_is_not_owned_in_strict_mode},
            {"front_and_tally_with_routes_pass_wiring_in_bench_mode",
             t_front_and_tally_with_routes_pass_wiring_in_bench_mode},
            {"front_and_tally_with_routes_pass_wiring_in_strict_mode",
             t_front_and_tally_with_routes_pass_wiring_in_strict_mode})
