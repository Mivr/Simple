#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/demo_bench.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"

static demo_bench bench;

static void t_plan_need_equals_the_three_declared_sizes(ctest_t *test) {
    evplan_counts counts = {0};
    demo_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, DEMO_PLAN_KINDS);
    CHECK_EQ_U64(test, counts.refs, DEMO_PLAN_REFS);
    CHECK_EQ_U64(test, counts.instances, DEMO_PLAN_INSTANCES);
}

static void t_plan_sizes_are_twenty_five_nineteen_and_four(ctest_t *test) {
    CHECK_EQ_U64(test, DEMO_PLAN_KINDS, 26);
    CHECK_EQ_U64(test, DEMO_PLAN_REFS, 19);
    CHECK_EQ_U64(test, DEMO_PLAN_INSTANCES, 4);
}

static void t_system_numbers_are_kiosk_first_and_tally_second(ctest_t *test) {
    CHECK_EQ_U64(test, DEMO_KIOSK, 0);
    CHECK_EQ_U64(test, DEMO_TALLY, 1);
    CHECK_EQ_STR(test, demo_application.systems[DEMO_KIOSK]->name, "kiosk");
    CHECK_EQ_STR(test, demo_application.systems[DEMO_TALLY]->name, "tally");
    CHECK_EQ_STR(test, demo_application.name, "demo");
}

static void t_strict_wiring_check_finds_nothing(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    CHECK_EQ_U64(test, demo_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_strict_plan_builds_ok(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
    CHECK(test, bench.plan.built);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), 2);
}

static void t_bench_mode_plan_builds_ok(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
}

static void t_application_without_first_route_fails_with_cross_system_without_link(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    demo_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, demo_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_CROSS_WITHOUT_LINK);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "cross-system-without-link");
    CHECK_EQ_U64(test, report.system, DEMO_KIOSK);
    CHECK_EQ_U64(test, report.kind, KIOSK_FOREIGN_COUNTS_ADD);
}

static void t_plan_of_application_without_first_route_is_refused_as_wiring(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    demo_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
    CHECK_EQ_U64(test, report.finding, EVWIRE_CROSS_WITHOUT_LINK);
    CHECK(test, !bench.plan.built);
}

static void t_application_without_first_route_still_builds_in_bench_mode(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    demo_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
}

CTEST_SUITE("demo_wiring",
            {"plan_need_equals_the_three_declared_sizes", t_plan_need_equals_the_three_declared_sizes},
            {"plan_sizes_are_twenty_five_nineteen_and_four", t_plan_sizes_are_twenty_five_nineteen_and_four},
            {"system_numbers_are_kiosk_first_and_tally_second", t_system_numbers_are_kiosk_first_and_tally_second},
            {"strict_wiring_check_finds_nothing", t_strict_wiring_check_finds_nothing},
            {"strict_plan_builds_ok", t_strict_plan_builds_ok},
            {"bench_mode_plan_builds_ok", t_bench_mode_plan_builds_ok},
            {"without_first_route_fails_with_cross_system_without_link",
             t_application_without_first_route_fails_with_cross_system_without_link},
            {"plan_of_application_without_first_route_is_refused_as_wiring",
             t_plan_of_application_without_first_route_is_refused_as_wiring},
            {"application_without_first_route_still_builds_in_bench_mode",
             t_application_without_first_route_still_builds_in_bench_mode})
