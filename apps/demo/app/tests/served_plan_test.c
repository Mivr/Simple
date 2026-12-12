#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/served_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"

static served_bench bench;

static uint32_t kinds_of(uint16_t system) {
    uint32_t total = 0;
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) total += bench.plan.systems[system].scope_entries[scope];
    return total;
}

static void t_the_served_plan_builds_in_strict_mode(ctest_t *test) {
    evplan_counts counts = {0};
    CHECK_EQ_U64(test, served_bench_build(&bench, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), 3);
    CHECK(test, evplan_need(&demo_served_application, &counts));
    CHECK_EQ_U64(test, counts.kinds, DEMO_SERVED_PLAN_KINDS);
    CHECK_EQ_U64(test, counts.refs, DEMO_SERVED_PLAN_REFS);
    CHECK_EQ_U64(test, counts.instances, DEMO_SERVED_PLAN_INSTANCES);
}

static void t_the_served_plan_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, served_bench_build(&bench, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, kinds_of(DEMO_SERVED_KIOSK), 9);
    CHECK_EQ_U64(test, kinds_of(DEMO_SERVED_TALLY), 19);
    CHECK_EQ_U64(test, kinds_of(DEMO_SERVED_FRONT), 49);
    CHECK_EQ_U64(test, DEMO_SERVED_PLAN_KINDS, 77);
    CHECK_EQ_U64(test, DEMO_SERVED_PLAN_REFS, 125);
    CHECK_EQ_U64(test, DEMO_SERVED_PLAN_INSTANCES, 18);
}

static void t_the_served_plan_builds_in_bench_mode_too(ctest_t *test) {
    CHECK_EQ_U64(test, served_bench_build(&bench, EVWIRE_BENCH), EVPLAN_OK);
}

static void t_the_systems_are_kiosk_tally_and_front(ctest_t *test) {
    CHECK_EQ_U64(test, demo_served_application.system_count, 3);
    CHECK_EQ_STR(test, demo_served_application.systems[DEMO_SERVED_KIOSK]->name, "kiosk");
    CHECK_EQ_STR(test, demo_served_application.systems[DEMO_SERVED_TALLY]->name, "tally");
    CHECK_EQ_STR(test, demo_served_application.systems[DEMO_SERVED_FRONT]->name, "demo_front");
    CHECK_EQ_STR(test, demo_served_application.name, "demo");
}

static void check_route(ctest_t *test, uint16_t index, const ev_route *want) {
    const ev_route *route = &demo_served_application.routes[index];
    CHECK_EQ_U64(test, route->from, want->from);
    CHECK_EQ_U64(test, route->from_kind, want->from_kind);
    CHECK_EQ_U64(test, route->into, want->into);
    CHECK_EQ_U64(test, route->into_kind, want->into_kind);
    CHECK(test, route->entry == want->entry);
    CHECK(test, !route->backfill);
}

static void t_the_served_routes_are_5_6s(ctest_t *test) {
    const ev_route wanted[DEMO_SERVED_ROUTES] = {
        {0, KIOSK_FOREIGN_COUNTS_ADD, 1, COUNTS_ADD, &counts_add_entry, false},
        {1, COUNTS_ADDED, 0, KIOSK_FOREIGN_COUNTS_ADDED, &counts_added_entry, false},
        {1, COUNTS_REFUSED, 0, KIOSK_FOREIGN_COUNTS_REFUSED, &counts_refused_entry, false},
        {1, COUNTS_ROLL_PRESENT, 0, DESK_ROLL_PRESENT, &roll_present_entry, false},
        {2, MCP_CALL_REQUEST_2, 1, TALLY_FOREIGN_CALL_REQUEST_2, &call_request_2_entry, false},
        {2, MCP_ENDPOINTS_VERDICT, 1, TALLY_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
        {2, MCP_CALLER_ASK, 1, COUNTS_CALLER_ASK, &caller_ask_entry, false},
        {1, COUNTS_CALL_REPLY, 2, MCP_CALL_REPLY, &call_reply_entry, false},
        {1, COUNTS_DECLARE_ROW, 2, MCP_DECLARE_ROW, &declare_row_entry, false},
        {1, COUNTS_CALLER_KNOWN, 2, MCP_CALLER_KNOWN, &caller_known_entry, false},
        {1, COUNTS_CALLER_REFUSED, 2, MCP_CALLER_REFUSED, &caller_refused_entry, false},
    };
    CHECK_EQ_U64(test, demo_served_application.route_count, DEMO_SERVED_ROUTES);
    for (uint16_t index = 0; index < DEMO_SERVED_ROUTES; index++) check_route(test, index, &wanted[index]);
}

static void t_no_route_carries_caller_gone(ctest_t *test) {
    for (uint16_t index = 0; index < demo_served_application.route_count; index++) {
        CHECK(test, demo_served_application.routes[index].entry != &caller_gone_entry);
    }
}

CTEST_SUITE("served_plan",
            {"the_served_plan_builds_in_strict_mode", t_the_served_plan_builds_in_strict_mode},
            {"the_served_plan_sizes_are_pinned", t_the_served_plan_sizes_are_pinned},
            {"the_served_plan_builds_in_bench_mode_too", t_the_served_plan_builds_in_bench_mode_too},
            {"the_systems_are_kiosk_tally_and_front", t_the_systems_are_kiosk_tally_and_front},
            {"the_served_routes_are_5_6s", t_the_served_routes_are_5_6s},
            {"no_route_carries_caller_gone", t_no_route_carries_caller_gone})
