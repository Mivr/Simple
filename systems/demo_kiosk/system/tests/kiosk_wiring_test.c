#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/tests/kiosk_bench.h"

static kiosk_bench bench;

static void t_kiosk_alone_passes_wiring_check_in_bench_mode_with_no_finding(ctest_t *test) {
    evwire_report report;
    kiosk_bench_describe(&bench);
    CHECK_EQ_U64(test, kiosk_bench_check(&bench, EVWIRE_BENCH, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_kiosk_alone_plan_builds_in_bench_mode(ctest_t *test) {
    evwire_report report;
    kiosk_bench_describe(&bench);
    CHECK_EQ_U64(test, kiosk_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
    CHECK(test, bench.plan.built);
}

static void t_kiosk_alone_strict_mode_reports_foreign_not_owned_first(ctest_t *test) {
    evwire_report report;
    kiosk_bench_describe(&bench);
    CHECK_EQ_U64(test, kiosk_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_FOREIGN);
    CHECK_EQ_U64(test, report.finding, EVWIRE_FOREIGN);
    CHECK_EQ_U64(test, report.system, 0);
    CHECK_EQ_U64(test, report.kind, KIOSK_FOREIGN_COUNTS_ADD);
    CHECK_EQ_U64(test, report.other, EVWIRE_NONE);
}

static void t_kiosk_alone_strict_plan_is_refused_as_wiring_with_same_finding(ctest_t *test) {
    evwire_report report;
    kiosk_bench_describe(&bench);
    CHECK_EQ_U64(test, kiosk_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
    CHECK_EQ_U64(test, report.finding, EVWIRE_FOREIGN);
    CHECK(test, !bench.plan.built);
}

CTEST_SUITE("kiosk_wiring",
            {"kiosk_alone_passes_wiring_check_in_bench_mode_with_no_finding",
             t_kiosk_alone_passes_wiring_check_in_bench_mode_with_no_finding},
            {"kiosk_alone_plan_builds_in_bench_mode", t_kiosk_alone_plan_builds_in_bench_mode},
            {"kiosk_alone_strict_mode_reports_foreign_not_owned_first",
             t_kiosk_alone_strict_mode_reports_foreign_not_owned_first},
            {"kiosk_alone_strict_plan_is_refused_as_wiring_with_same_finding",
             t_kiosk_alone_strict_plan_is_refused_as_wiring_with_same_finding})
