#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_bench.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/system/venue_system.h"

enum { VENUE_BOUND = 836296, FRONT_BOUND = 1185992 };

static club_bench bench;
static evwire_report report;

static uint64_t larger(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t largest_input_bound(uint16_t system) {
    const ev_system *declared = club_application.systems[system];
    uint64_t bound = evplan_step_bound(&bench.plan, system, EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < declared->input_count; index++) {
        bound = larger(bound, evplan_step_bound(&bench.plan, system, declared->inputs[index].kind, false));
    }
    return bound;
}

static uint64_t largest_bound(uint16_t system) {
    uint64_t bound = larger(largest_input_bound(system), evplan_step_bound(&bench.plan, system, EV_KIND_STEP_REFUSED, true));
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->into == system) bound = larger(bound, evplan_step_bound(&bench.plan, system, route->into_kind, true));
    }
    return bound;
}

static void t_plan_need_equals_the_three_declared_sizes(ctest_t *test) {
    evplan_counts counts = {0};
    club_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, CLUB_PLAN_KINDS);
    CHECK_EQ_U64(test, counts.refs, CLUB_PLAN_REFS);
    CHECK_EQ_U64(test, counts.instances, CLUB_PLAN_INSTANCES);
}

static void t_plan_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, CLUB_PLAN_KINDS, 119);
    CHECK_EQ_U64(test, CLUB_PLAN_REFS, 152);
    CHECK_EQ_U64(test, CLUB_PLAN_INSTANCES, 22);
    CHECK_EQ_U64(test, CLUB_ROUTES, 10);
    CHECK_EQ_U64(test, CLUB_BINDINGS, 9);
}

static void t_the_systems_are_venue_and_front(ctest_t *test) {
    CHECK_EQ_STR(test, club_application.name, "club");
    CHECK_EQ_U64(test, club_application.system_count, 2);
    CHECK(test, club_application.systems[CLUB_VENUE] == &venue_system);
    CHECK(test, club_application.systems[CLUB_FRONT] == &front_system);
    CHECK_EQ_U64(test, VENUE_SYSTEM_NUMBER, CLUB_VENUE + 1u);
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, 4);
}

static void t_strict_wiring_check_finds_nothing(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_strict_plan_builds_in_both_modes(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), 2);
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
}

static void t_without_the_envelope_route_the_check_fails(ctest_t *test) {
    club_bench_describe(&bench);
    club_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, club_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_CROSS_WITHOUT_LINK);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "cross-system-without-link");
    CHECK_EQ_U64(test, report.system, CLUB_VENUE);
    CHECK_EQ_U64(test, report.kind, VENUE_FOREIGN_CALL_REQUEST_1);
}

static void t_the_plan_without_the_envelope_route_is_refused_as_wiring(ctest_t *test) {
    club_bench_describe(&bench);
    club_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
    CHECK(test, !bench.plan.built);
    club_bench_describe(&bench);
    club_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
}

static const evwire_finding removed_finding[CLUB_ROUTES] = {
    EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_OK, EVWIRE_NO_SUBSCRIBER, EVWIRE_NO_SUBSCRIBER,
    EVWIRE_OK, EVWIRE_OK, EVWIRE_NO_SUBSCRIBER, EVWIRE_NO_SUBSCRIBER, EVWIRE_NO_SUBSCRIBER,
};

static void t_each_removed_route_gives_its_finding(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) {
        club_bench_describe(&bench);
        club_bench_remove_route(&bench, index);
        CHECK_EQ_U64(test, club_bench_check(&bench, EVWIRE_STRICT, &report), removed_finding[index]);
        CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report),
                     removed_finding[index] == EVWIRE_OK ? EVPLAN_OK : EVPLAN_WIRING);
    }
}

static void check_route(ctest_t *test, uint16_t index, const ev_route *want) {
    const ev_route *route = &club_application.routes[index];
    CHECK_EQ_U64(test, route->from, want->from);
    CHECK_EQ_U64(test, route->from_kind, want->from_kind);
    CHECK_EQ_U64(test, route->into, want->into);
    CHECK_EQ_U64(test, route->into_kind, want->into_kind);
    CHECK(test, route->entry == want->entry);
    CHECK(test, !route->backfill);
}

static void t_the_routes_are_section_2_3s_for_phase_3(ctest_t *test) {
    const ev_route wanted[CLUB_ROUTES] = {
        {1, MCP_CALL_REQUEST_1, 0, VENUE_FOREIGN_CALL_REQUEST_1, &call_request_1_entry, false},
        {1, MCP_ENDPOINTS_VERDICT, 0, VENUE_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
        {1, MCP_CALLER_ASK, 0, PEOPLE_CALLER_ASK, &caller_ask_entry, false},
        {0, PEOPLE_CALL_REPLY, 1, MCP_CALL_REPLY, &call_reply_entry, false},
        {0, RESERVATIONS_CALL_REPLY, 1, MCP_CALL_REPLY, &call_reply_entry, false},
        {0, PEOPLE_DECLARE_ROW, 1, MCP_DECLARE_ROW, &declare_row_entry, false},
        {0, RESERVATIONS_DECLARE_ROW, 1, MCP_DECLARE_ROW, &declare_row_entry, false},
        {0, PEOPLE_CALLER_KNOWN, 1, MCP_CALLER_KNOWN, &caller_known_entry, false},
        {0, PEOPLE_CALLER_GONE, 1, MCP_CALLER_GONE, &caller_gone_entry, false},
        {0, PEOPLE_CALLER_REFUSED, 1, MCP_CALLER_REFUSED, &caller_refused_entry, false},
    };
    CHECK_EQ_U64(test, club_application.route_count, CLUB_ROUTES);
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) check_route(test, index, &wanted[index]);
}

static void t_the_step_bounds_are_pinned_and_below_the_budgets(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK_EQ_U64(test, largest_bound(CLUB_VENUE), VENUE_BOUND);
    CHECK_EQ_U64(test, largest_bound(CLUB_FRONT), FRONT_BOUND);
    CHECK(test, largest_bound(CLUB_VENUE) + EV_STEP_REFUSAL_BYTES <= venue_system.step_bytes);
    CHECK(test, largest_bound(CLUB_FRONT) + EV_STEP_REFUSAL_BYTES <= front_system.step_bytes);
}

static void t_the_budgets_are_the_phase_3_ones(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.step_bytes, 1048576);
    CHECK_EQ_U64(test, front_system.step_bytes, 2097152);
    CHECK_EQ_U64(test, venue_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, front_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, venue_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, front_system.inbox_bytes, 131072);
}

CTEST_SUITE("club_wiring",
            {"plan_need_equals_the_three_declared_sizes", t_plan_need_equals_the_three_declared_sizes},
            {"plan_sizes_are_pinned", t_plan_sizes_are_pinned},
            {"the_systems_are_venue_and_front", t_the_systems_are_venue_and_front},
            {"strict_wiring_check_finds_nothing", t_strict_wiring_check_finds_nothing},
            {"strict_plan_builds_in_both_modes", t_strict_plan_builds_in_both_modes},
            {"without_the_envelope_route_the_check_fails", t_without_the_envelope_route_the_check_fails},
            {"the_plan_without_the_envelope_route_is_refused_as_wiring",
             t_the_plan_without_the_envelope_route_is_refused_as_wiring},
            {"each_removed_route_gives_its_finding", t_each_removed_route_gives_its_finding},
            {"the_routes_are_section_2_3s_for_phase_3", t_the_routes_are_section_2_3s_for_phase_3},
            {"the_step_bounds_are_pinned_and_below_the_budgets", t_the_step_bounds_are_pinned_and_below_the_budgets},
            {"the_budgets_are_the_phase_3_ones", t_the_budgets_are_the_phase_3_ones})
