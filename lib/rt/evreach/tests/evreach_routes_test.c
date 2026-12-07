#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evreach/tests/expect.h"
#include "lib/rt/evreach/tests/fixtures/fixtures.h"
#include "lib/rt/evreach/tests/kit.h"

enum { NONE = EVWIRE_NONE, PAST = 2 };

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    evreach_expect_found(test, &kit->application, &expect);
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH, &expect);
}

static void passes(ctest_t *test, kit_app *kit) {
    evreach_expect_passes(test, &kit->application);
}

static void t_route_from_past_the_systems_passes_wiring_and_is_finding_20(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit->routes[1].from = PAST;
    found(test, kit, (expect_report){EVWIRE_ROUTE, PAST, NONE, NONE, COUNTS_ADDED, 1});
    kit->routes[1].from = EVWIRE_NONE;
    found(test, kit, (expect_report){EVWIRE_ROUTE, EVWIRE_NONE, NONE, NONE, COUNTS_ADDED, 1});
    kit->routes[1].from = DEMO_TALLY;
    passes(test, kit);
}

static void t_route_into_past_the_systems_passes_wiring_and_is_finding_20(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit->routes[3].into = PAST;
    found(test, kit, (expect_report){EVWIRE_ROUTE, PAST, NONE, NONE, DESK_ROLL_PRESENT, 3});
    kit->routes[3].into = DEMO_KIOSK;
    passes(test, kit);
}

static void t_route_from_past_reported_before_into_past(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit->routes[2].from = 7;
    kit->routes[2].into = 8;
    found(test, kit, (expect_report){EVWIRE_ROUTE, 7, NONE, NONE, COUNTS_REFUSED, 2});
    kit->routes[2].from = DEMO_TALLY;
    found(test, kit, (expect_report){EVWIRE_ROUTE, 8, NONE, NONE, FOREIGN_COUNTS_REFUSED, 2});
    kit->routes[2].into = DEMO_KIOSK;
    passes(test, kit);
}

static void t_route_from_and_into_one_system(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit->routes[0].into = DEMO_KIOSK;
    kit->routes[0].into_kind = FOREIGN_COUNTS_ADD;
    found(test, kit, (expect_report){EVWIRE_ROUTE, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_ADD, 0});
    kit->routes[0] = evreach_demo_application.routes[0];
    passes(test, kit);
}

static void t_route_twice_with_one_source_and_target(ctest_t *test) {
    kit_app *kit = kit_fleet();
    kit->routes[6] = fleet_application.routes[FLEET_INTO_DEPOT];
    kit->application.route_count = 7;
    found(test, kit, (expect_report){EVWIRE_ROUTE, DEMO_TALLY, NONE, NONE, COUNTS_ROLL_PRESENT, 6});
    kit->application.route_count = 6;
    passes(test, kit);
}

static void t_route_listed_twice(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit->routes[4] = evreach_demo_application.routes[0];
    kit->application.route_count = 5;
    found(test, kit, (expect_report){EVWIRE_ROUTE, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_ADD, 4});
}

static void t_one_kind_routed_to_two_systems_passes(ctest_t *test) {
    kit_app *kit = kit_fleet();
    CHECK_EQ_U64(test, kit->routes[3].from_kind, kit->routes[FLEET_INTO_DEPOT].from_kind);
    CHECK(test, kit->routes[3].into != kit->routes[FLEET_INTO_DEPOT].into);
    passes(test, kit);
}

static void t_two_routes_into_one_kind_pass(ctest_t *test) {
    kit_app *kit = kit_fleet();
    CHECK_EQ_U64(test, kit->routes[3].into_kind, kit->routes[FLEET_FROM_DEPOT].into_kind);
    CHECK_EQ_U64(test, kit->routes[3].into, kit->routes[FLEET_FROM_DEPOT].into);
    passes(test, kit);
    kit->application.route_count = FLEET_FROM_DEPOT;
    passes(test, kit);
}

static void t_route_into_an_own_kind_passes(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    CHECK_EQ_U64(test, kit->routes[3].into_kind, DESK_ROLL_PRESENT);
    passes(test, kit);
}

static void t_earlier_route_reported_first(ctest_t *test) {
    kit_app *kit = kit_fleet();
    kit->routes[6] = fleet_application.routes[FLEET_INTO_DEPOT];
    kit->application.route_count = 7;
    kit->routes[5].into = 3;
    found(test, kit, (expect_report){EVWIRE_ROUTE, 3, NONE, NONE, DESK_ROLL_PRESENT, 5});
    kit->routes[5].into = DEMO_KIOSK;
    found(test, kit, (expect_report){EVWIRE_ROUTE, DEMO_TALLY, NONE, NONE, COUNTS_ROLL_PRESENT, 6});
}

CTEST_SUITE("evreach_routes",
            {"route_from_past_the_systems_passes_wiring_and_is_finding_20",
             t_route_from_past_the_systems_passes_wiring_and_is_finding_20},
            {"route_into_past_the_systems_passes_wiring_and_is_finding_20",
             t_route_into_past_the_systems_passes_wiring_and_is_finding_20},
            {"route_from_past_reported_before_into_past", t_route_from_past_reported_before_into_past},
            {"route_from_and_into_one_system", t_route_from_and_into_one_system},
            {"route_twice_with_one_source_and_target", t_route_twice_with_one_source_and_target},
            {"route_listed_twice", t_route_listed_twice},
            {"one_kind_routed_to_two_systems_passes", t_one_kind_routed_to_two_systems_passes},
            {"two_routes_into_one_kind_pass", t_two_routes_into_one_kind_pass},
            {"route_into_an_own_kind_passes", t_route_into_an_own_kind_passes},
            {"earlier_route_reported_first", t_earlier_route_reported_first})
