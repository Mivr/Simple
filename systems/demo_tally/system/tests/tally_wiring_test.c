#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/system/tests/tally_bench.h"

static tally_bench bench;

static void t_tally_alone_passes_wiring_check_in_bench_mode_with_no_finding(ctest_t *test) {
    evwire_report report;
    tally_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_bench_check(&bench, EVWIRE_BENCH, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_tally_alone_plan_builds_in_bench_mode(ctest_t *test) {
    evwire_report report;
    tally_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
    CHECK(test, bench.plan.built);
}

static void t_tally_alone_in_strict_mode_reports_event_without_subscriber(ctest_t *test) {
    evwire_report report;
    tally_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
    CHECK_EQ_U64(test, report.finding, EVWIRE_NO_SUBSCRIBER);
    CHECK_EQ_U64(test, report.system, 0);
    CHECK_EQ_U64(test, report.subsystem, 0);
    CHECK_EQ_U64(test, report.instance, 0);
    CHECK_EQ_U64(test, report.kind, COUNTS_REFUSED);
}

static void t_tally_alone_in_strict_mode_passes_the_structural_findings(ctest_t *test) {
    evwire_report report;
    tally_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_OK);
}

static void t_tally_alone_strict_plan_is_refused_as_wiring_with_same_finding(ctest_t *test) {
    evwire_report report;
    tally_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
    CHECK_EQ_U64(test, report.finding, EVWIRE_NO_SUBSCRIBER);
    CHECK(test, !bench.plan.built);
}

CTEST_SUITE("tally_wiring",
            {"tally_alone_passes_wiring_check_in_bench_mode_with_no_finding",
             t_tally_alone_passes_wiring_check_in_bench_mode_with_no_finding},
            {"tally_alone_plan_builds_in_bench_mode", t_tally_alone_plan_builds_in_bench_mode},
            {"tally_alone_in_strict_mode_reports_event_without_subscriber",
             t_tally_alone_in_strict_mode_reports_event_without_subscriber},
            {"tally_alone_in_strict_mode_passes_the_structural_findings",
             t_tally_alone_in_strict_mode_passes_the_structural_findings},
            {"tally_alone_strict_plan_is_refused_as_wiring_with_same_finding",
             t_tally_alone_strict_plan_is_refused_as_wiring_with_same_finding})
