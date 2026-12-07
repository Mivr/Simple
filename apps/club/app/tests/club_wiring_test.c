#include <stdbool.h>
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
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/system/venue_system.h"

enum { VENUE_BOUND = 2329936, FRONT_BOUND = 1916000 };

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
    CHECK_EQ_U64(test, CLUB_PLAN_KINDS, 264);
    CHECK_EQ_U64(test, CLUB_PLAN_REFS, 266);
    CHECK_EQ_U64(test, CLUB_PLAN_INSTANCES, 50);
    CHECK_EQ_U64(test, CLUB_ROUTES, 25);
    CHECK_EQ_U64(test, CLUB_BINDINGS, 12);
}

static void t_the_systems_are_venue_and_front(ctest_t *test) {
    CHECK_EQ_STR(test, club_application.name, "club");
    CHECK_EQ_U64(test, club_application.system_count, 4);
    CHECK(test, club_application.systems[CLUB_VENUE] == &venue_system);
    CHECK(test, club_application.systems[CLUB_FRONT] == &front_system);
    CHECK_EQ_STR(test, club_application.systems[CLUB_MONEY]->name, "money");
    CHECK_EQ_STR(test, club_application.systems[CLUB_OUTSIDE]->name, "outside");
    CHECK_EQ_U64(test, VENUE_SYSTEM_NUMBER, 1);
    CHECK_EQ_U64(test, CLUB_MONEY + 1u, 2);
    CHECK_EQ_U64(test, CLUB_OUTSIDE + 1u, 3);
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, CLUB_FRONT + 1u);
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
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), 4);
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
    EVWIRE_NO_SUBSCRIBER, EVWIRE_NO_SUBSCRIBER, EVWIRE_NO_SUBSCRIBER, EVWIRE_OK, EVWIRE_OK,
    EVWIRE_OK, EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK,
    EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK,
    EVWIRE_CROSS_WITHOUT_LINK, EVWIRE_CROSS_WITHOUT_LINK,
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

static const ev_route wanted_routes[CLUB_ROUTES] = {
    {CLUB_FRONT, MCP_CALL_REQUEST_1, CLUB_VENUE, VENUE_FOREIGN_CALL_REQUEST_1, &call_request_1_entry, false},
    {CLUB_FRONT, MCP_ENDPOINTS_VERDICT, CLUB_VENUE, VENUE_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
    {CLUB_FRONT, MCP_CALLER_ASK, CLUB_VENUE, PEOPLE_CALLER_ASK, &caller_ask_entry, false},
    {CLUB_VENUE, PEOPLE_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry, false},
    {CLUB_VENUE, RESERVATIONS_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry, false},
    {CLUB_VENUE, PEOPLE_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry, false},
    {CLUB_VENUE, RESERVATIONS_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry, false},
    {CLUB_VENUE, PEOPLE_CALLER_KNOWN, CLUB_FRONT, MCP_CALLER_KNOWN, &caller_known_entry, false},
    {CLUB_VENUE, PEOPLE_CALLER_GONE, CLUB_FRONT, MCP_CALLER_GONE, &caller_gone_entry, false},
    {CLUB_VENUE, PEOPLE_CALLER_REFUSED, CLUB_FRONT, MCP_CALLER_REFUSED, &caller_refused_entry, false},
    {CLUB_VENUE, CALENDAR_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry, false},
    {CLUB_VENUE, STAFF_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry, false},
    {CLUB_VENUE, FEEDBACK_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry, false},
    {CLUB_VENUE, CALENDAR_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry, false},
    {CLUB_VENUE, STAFF_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry, false},
    {CLUB_VENUE, FEEDBACK_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry, false},
    {CLUB_MONEY, MONEY_SALES_NIGHT_FIGURES, CLUB_VENUE, VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES,
     &money_sales_night_figures_entry, false},
    {CLUB_MONEY, BOOKS_FISCAL_DEVICE_SET, CLUB_VENUE, VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET,
     &books_fiscal_device_set_entry, false},
    {CLUB_FRONT, NOTIFY_OPENED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED, &notify_opened_entry, false},
    {CLUB_FRONT, NOTIFY_REJECTED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry, false},
    {CLUB_VENUE, VENUE_FOREIGN_NOTIFY_RAISE, CLUB_FRONT, NOTIFY_RAISE, &notify_raise_entry, false},
    {CLUB_VENUE, PEOPLE_ADDED, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_ADDED, &people_added_entry, false},
    {CLUB_VENUE, PEOPLE_NAMED, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_NAMED, &people_named_entry, false},
    {CLUB_VENUE, PEOPLE_EMAIL_SET, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry, false},
    {CLUB_VENUE, PEOPLE_REMOVED, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_REMOVED, &people_removed_entry, false},
};

static void t_the_routes_are_section_2_3s(ctest_t *test) {
    CHECK_EQ_U64(test, club_application.route_count, CLUB_ROUTES);
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) check_route(test, index, &wanted_routes[index]);
}

static bool route_present(const ev_route *want) {
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->from == want->from && route->from_kind == want->from_kind && route->into == want->into &&
            route->into_kind == want->into_kind && route->entry == want->entry) {
            return true;
        }
    }
    return false;
}

static void t_every_route_the_club_needs_is_present(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) CHECK(test, route_present(&wanted_routes[index]));
    CHECK_EQ_U64(test, club_application.route_count, CLUB_ROUTES);
}

static void check_no_state(ctest_t *test, const ev_subsystem *subsystem, uint16_t instances) {
    CHECK_EQ_U64(test, subsystem->instance_count, instances);
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        CHECK_EQ_U64(test, subsystem->instances[index].state_bytes, 0);
        CHECK(test, subsystem->instances[index].state == NULL);
        CHECK(test, subsystem->instances[index].initial == NULL);
        CHECK_EQ_U64(test, subsystem->instances[index].module->state_bytes, 0);
        CHECK_EQ_U64(test, subsystem->instances[index].bind_count, 0);
    }
}

static void t_the_placeholders_hold_no_state_and_take_no_input(ctest_t *test) {
    const uint16_t subsystems[2] = {2, 1};
    for (uint16_t system = CLUB_MONEY; system <= CLUB_OUTSIDE; system++) {
        const ev_system *placeholder = club_application.systems[system];
        CHECK_EQ_U64(test, placeholder->step_bytes, 4096);
        CHECK_EQ_U64(test, placeholder->subsystem_count, subsystems[system - CLUB_MONEY]);
        for (uint16_t index = 0; index < placeholder->subsystem_count; index++) {
            check_no_state(test, &placeholder->subsystems[index], system == CLUB_MONEY ? 1u : 0u);
        }
        CHECK_EQ_U64(test, placeholder->input_count, 0);
        CHECK_EQ_U64(test, placeholder->outlet_count, 0);
        CHECK_EQ_U64(test, placeholder->shared_count, 0);
    }
}

static void t_money_declares_its_catalogs_and_front_runs_notify(ctest_t *test) {
    const ev_system *money = club_application.systems[CLUB_MONEY];
    CHECK_EQ_STR(test, money->subsystems[0].catalog->name, "money.money");
    CHECK_EQ_STR(test, money->subsystems[1].catalog->name, "money.books");
    CHECK_EQ_STR(test, front_system.subsystems[1].catalog->name, "front.notify");
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, 4);
    CHECK_EQ_U64(test, front_system.subsystems[1].instance_count, FRONT_NOTIFY_INSTANCES);
    CHECK_EQ_U64(test, front_system.shared_count, FRONT_SHARED_INSTANCES);
    CHECK(test, front_system.foreign == &front_foreign);
}

static void t_the_step_bounds_are_pinned_and_below_the_budgets(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK_EQ_U64(test, largest_bound(CLUB_VENUE), VENUE_BOUND);
    CHECK_EQ_U64(test, largest_bound(CLUB_FRONT), FRONT_BOUND);
    CHECK(test, largest_bound(CLUB_VENUE) + EV_STEP_REFUSAL_BYTES <= venue_system.step_bytes);
    CHECK(test, largest_bound(CLUB_FRONT) + EV_STEP_REFUSAL_BYTES <= front_system.step_bytes);
}

static void t_the_budgets_are_the_phase_4_ones(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, front_system.step_bytes, 2097152);
    CHECK_EQ_U64(test, venue_system.inbox_inputs, 5);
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
            {"the_routes_are_section_2_3s", t_the_routes_are_section_2_3s},
            {"every_route_the_club_needs_is_present", t_every_route_the_club_needs_is_present},
            {"the_placeholders_hold_no_state_and_take_no_input", t_the_placeholders_hold_no_state_and_take_no_input},
            {"money_declares_its_catalogs_and_front_runs_notify", t_money_declares_its_catalogs_and_front_runs_notify},
            {"the_step_bounds_are_pinned_and_below_the_budgets", t_the_step_bounds_are_pinned_and_below_the_budgets},
            {"the_budgets_are_the_phase_4_ones", t_the_budgets_are_the_phase_4_ones})
