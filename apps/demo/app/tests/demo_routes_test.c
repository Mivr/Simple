#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/demo_bench.h"
#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static demo_bench bench;

static evwire_finding strict_finding_without_route(uint16_t index, evwire_report *report) {
    demo_bench_describe(&bench);
    demo_bench_remove_route(&bench, index);
    return demo_bench_check(&bench, EVWIRE_STRICT, report);
}

static void check_route(ctest_t *test, uint16_t index, const ev_route *expected) {
    const ev_route *route = &demo_application.routes[index];
    CHECK_EQ_U64(test, route->from, expected->from);
    CHECK_EQ_U64(test, route->from_kind, expected->from_kind);
    CHECK_EQ_U64(test, route->into, expected->into);
    CHECK_EQ_U64(test, route->into_kind, expected->into_kind);
    CHECK(test, route->entry == expected->entry);
    CHECK(test, !route->backfill);
}

static void t_application_has_the_four_routes_of_the_listing_in_order(ctest_t *test) {
    const ev_route listing[] = {
        {.from = DEMO_KIOSK, .from_kind = KIOSK_FOREIGN_COUNTS_ADD, .into = DEMO_TALLY, .into_kind = COUNTS_ADD,
         .entry = &counts_add_entry},
        {.from = DEMO_TALLY, .from_kind = COUNTS_ADDED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_ADDED,
         .entry = &counts_added_entry},
        {.from = DEMO_TALLY, .from_kind = COUNTS_REFUSED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_REFUSED,
         .entry = &counts_refused_entry},
        {.from = DEMO_TALLY, .from_kind = COUNTS_ROLL_PRESENT, .into = DEMO_KIOSK, .into_kind = DESK_ROLL_PRESENT,
         .entry = &roll_present_entry},
    };
    CHECK_EQ_U64(test, demo_application.route_count, 4);
    for (uint16_t index = 0; index < 4; index++) check_route(test, index, &listing[index]);
}

static void t_application_without_second_route_fails_with_cross_system_without_link(ctest_t *test) {
    evwire_report report;
    CHECK_EQ_U64(test, strict_finding_without_route(1, &report), EVWIRE_CROSS_WITHOUT_LINK);
    CHECK_EQ_U64(test, report.system, DEMO_KIOSK);
    CHECK_EQ_U64(test, report.kind, KIOSK_FOREIGN_COUNTS_ADDED);
}

static void t_application_without_third_route_fails_with_cross_system_without_link(ctest_t *test) {
    evwire_report report;
    CHECK_EQ_U64(test, strict_finding_without_route(2, &report), EVWIRE_CROSS_WITHOUT_LINK);
    CHECK_EQ_U64(test, report.system, DEMO_KIOSK);
    CHECK_EQ_U64(test, report.kind, KIOSK_FOREIGN_COUNTS_REFUSED);
}

static void t_application_without_fourth_route_fails_with_event_without_subscriber(ctest_t *test) {
    evwire_report report;
    CHECK_EQ_U64(test, strict_finding_without_route(3, &report), EVWIRE_NO_SUBSCRIBER);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "event-without-subscriber");
    CHECK_EQ_U64(test, report.system, DEMO_TALLY);
    CHECK_EQ_U64(test, report.kind, COUNTS_ROLL_PRESENT);
}

static void t_plan_of_application_without_any_one_route_is_refused_as_wiring(ctest_t *test) {
    evwire_report report;
    for (uint16_t index = 0; index < 4; index++) {
        demo_bench_describe(&bench);
        demo_bench_remove_route(&bench, index);
        CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
        CHECK(test, !bench.plan.built);
    }
}

static void t_route_with_an_entry_that_does_not_match_its_kinds_fails_with_entry_mismatch(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    bench.routes[0].entry = &counts_added_entry;
    CHECK_EQ_U64(test, demo_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_ENTRY_MISMATCH);
    CHECK_EQ_U64(test, report.system, DEMO_KIOSK);
}

static void t_route_with_a_destination_kind_of_another_entry_fails_with_entry_mismatch(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    bench.routes[0].into_kind = COUNTS_REFUSED;
    CHECK_EQ_U64(test, demo_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_ENTRY_MISMATCH);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
}

static void t_route_with_an_origin_kind_unknown_to_its_system_fails_with_kind_unknown(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    bench.routes[3].from_kind = (uint16_t)(COUNTS_SCOPE * EV_SCOPE_KINDS + counts_catalog.entry_count);
    CHECK_EQ_U64(test, demo_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_UNKNOWN_KIND);
}

static void t_systems_in_the_other_order_with_routes_unchanged_fail_with_kind_unknown(ctest_t *test) {
    evwire_report report;
    demo_bench_describe(&bench);
    demo_bench_swap_systems(&bench, false);
    CHECK_EQ_U64(test, demo_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_UNKNOWN_KIND);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
}

static void t_systems_in_the_other_order_with_routes_renumbered_still_build(ctest_t *test) {
    evwire_report report;
    const ev_system *tally = demo_application.systems[DEMO_TALLY];
    demo_bench_describe(&bench);
    demo_bench_swap_systems(&bench, true);
    CHECK_EQ_U64(test, demo_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK(test, evplan_instance_at(&bench.plan, 0, 0)->module == tally->subsystems[0].instances[0].module);
}

CTEST_SUITE("demo_routes",
            {"application_has_the_four_routes_of_the_listing_in_order",
             t_application_has_the_four_routes_of_the_listing_in_order},
            {"without_second_route_fails_with_cross_system_without_link",
             t_application_without_second_route_fails_with_cross_system_without_link},
            {"without_third_route_fails_with_cross_system_without_link",
             t_application_without_third_route_fails_with_cross_system_without_link},
            {"without_fourth_route_fails_with_event_without_subscriber",
             t_application_without_fourth_route_fails_with_event_without_subscriber},
            {"plan_of_application_without_any_one_route_is_refused_as_wiring",
             t_plan_of_application_without_any_one_route_is_refused_as_wiring},
            {"route_with_a_wrong_entry_fails_with_entry_mismatch",
             t_route_with_an_entry_that_does_not_match_its_kinds_fails_with_entry_mismatch},
            {"route_into_a_kind_of_another_entry_fails_with_entry_mismatch",
             t_route_with_a_destination_kind_of_another_entry_fails_with_entry_mismatch},
            {"route_from_an_unknown_kind_fails_with_kind_unknown",
             t_route_with_an_origin_kind_unknown_to_its_system_fails_with_kind_unknown},
            {"swapped_systems_with_old_route_numbers_fail_with_kind_unknown",
             t_systems_in_the_other_order_with_routes_unchanged_fail_with_kind_unknown},
            {"swapped_systems_with_renumbered_routes_still_build",
             t_systems_in_the_other_order_with_routes_renumbered_still_build})
