#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"

static void expect_need(ctest_t *test, const ev_application *application, const evplan_counts *expected) {
    evplan_counts counts = {7, 7, 7};
    CHECK(test, evplan_need(application, &counts));
    CHECK_EQ_U64(test, counts.kinds, expected->kinds);
    CHECK_EQ_U64(test, counts.refs, expected->refs);
    CHECK_EQ_U64(test, counts.instances, expected->instances);
}

static void t_need_matches_the_demo_table_sizes(ctest_t *test) {
    const evplan_counts demo = {15, 15, 4};
    expect_need(test, &evplan_demo_application, &demo);
}

static void t_need_counts_every_catalog_of_every_system(ctest_t *test) {
    const evplan_counts fleet = {18, 19, 6};
    const evplan_counts ledger = {9, 5, 5};
    const evplan_counts chain = {11, 8, 1};
    expect_need(test, &evplan_fleet_application, &fleet);
    expect_need(test, &evplan_ledger_application, &ledger);
    expect_need(test, &chain_application, &chain);
}

static void t_need_counts_one_reference_per_bound_kind(ctest_t *test) {
    const evplan_counts wide = {9, 8, 7};
    expect_need(test, &evplan_wide_application, &wide);
}

static void t_need_counts_a_route_as_one_target(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    evplan_counts counts;
    kit->routes[4] = kit->routes[0];
    kit->routes[4].into_kind = COUNTS_ADDED;
    kit->application.route_count = 5;
    CHECK(test, evplan_need(&kit->application, &counts));
    CHECK_EQ_U64(test, counts.refs, 16);
}

static void t_need_refuses_a_null_application_or_counts(ctest_t *test) {
    evplan_counts counts = {7, 7, 7};
    CHECK(test, !evplan_need(NULL, &counts));
    CHECK_EQ_U64(test, counts.kinds + counts.refs + counts.instances, 0);
    CHECK(test, !evplan_need(&evplan_demo_application, NULL));
}

static void t_need_refuses_a_list_null_with_a_count(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    evplan_counts counts;
    evplan_kit_system(kit, DEMO_TALLY)->subsystems = NULL;
    CHECK(test, !evplan_need(&kit->application, &counts));
    kit = evplan_kit_demo();
    evplan_kit_module_named(kit, "desk.desk")->handlers[0].emits = NULL;
    CHECK(test, !evplan_need(&kit->application, &counts));
    kit = evplan_kit_demo();
    kit->application.routes = NULL;
    CHECK(test, !evplan_need(&kit->application, &counts));
    kit = evplan_kit_demo();
    evplan_kit_subsystem(kit, DEMO_KIOSK, 0)->catalog = NULL;
    CHECK(test, !evplan_need(&kit->application, &counts));
}

static void t_need_refuses_counts_past_the_declaration_limits(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    evplan_counts counts;
    evplan_kit_subsystem(kit, DEMO_KIOSK, 0)->instance_count = EV_MAX_INSTANCES + 1;
    CHECK(test, !evplan_need(&kit->application, &counts));
    kit = evplan_kit_demo();
    kit->application.system_count = EV_MAX_SYSTEMS + 1;
    CHECK(test, !evplan_need(&kit->application, &counts));
}

CTEST_SUITE("evplan_need",
            {"need_matches_the_demo_table_sizes", t_need_matches_the_demo_table_sizes},
            {"need_counts_every_catalog_of_every_system", t_need_counts_every_catalog_of_every_system},
            {"need_counts_one_reference_per_bound_kind", t_need_counts_one_reference_per_bound_kind},
            {"need_counts_a_route_as_one_target", t_need_counts_a_route_as_one_target},
            {"need_refuses_a_null_application_or_counts", t_need_refuses_a_null_application_or_counts},
            {"need_refuses_a_list_null_with_a_count", t_need_refuses_a_list_null_with_a_count},
            {"need_refuses_counts_past_the_declaration_limits", t_need_refuses_counts_past_the_declaration_limits})
