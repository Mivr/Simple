#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_bench.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/system/front_system.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/system/venue_system.h"

enum { VENUE_BOUND = 2332792, MONEY_BOUND = 3882496, OUTSIDE_BOUND = 697016, FRONT_BOUND = 2047328 };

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
    CHECK_EQ_U64(test, CLUB_PLAN_KINDS, 507);
    CHECK_EQ_U64(test, CLUB_PLAN_REFS, 957);
    CHECK_EQ_U64(test, CLUB_PLAN_INSTANCES, 124);
    CHECK_EQ_U64(test, CLUB_ROUTES, 129);
    CHECK_EQ_U64(test, CLUB_BINDINGS, 43);
    CHECK_EQ_U64(test, CLUB_TABLES, 12);
}

static void t_the_systems_are_venue_money_outside_and_front(ctest_t *test) {
    CHECK_EQ_STR(test, club_application.name, "club");
    CHECK_EQ_U64(test, club_application.system_count, CLUB_SYSTEMS);
    CHECK(test, club_application.systems[CLUB_VENUE] == &venue_system);
    CHECK(test, club_application.systems[CLUB_MONEY] == &money_system);
    CHECK(test, club_application.systems[CLUB_OUTSIDE] == &outside_system);
    CHECK(test, club_application.systems[CLUB_FRONT] == &front_system);
    CHECK_EQ_U64(test, VENUE_SYSTEM_NUMBER, CLUB_VENUE + 1u);
    CHECK_EQ_U64(test, MONEY_SYSTEM_NUMBER, CLUB_MONEY + 1u);
    CHECK_EQ_U64(test, OUTSIDE_SYSTEM_NUMBER, CLUB_OUTSIDE + 1u);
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

static void t_no_placeholder_is_left(ctest_t *test) {
    CHECK_EQ_U64(test, money_system.subsystem_count, 5);
    CHECK_EQ_U64(test, outside_system.subsystem_count, 4);
    CHECK(test, money_system.foreign == &money_foreign);
    CHECK(test, outside_system.foreign == &outside_foreign);
    CHECK(test, venue_system.foreign == &venue_foreign);
    CHECK(test, front_system.foreign == &front_foreign);
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        CHECK(test, club_application.systems[system]->step_bytes > 4096u);
        CHECK(test, club_application.systems[system]->input_count > 0u);
    }
}

static void t_each_system_declares_its_catalogs_and_front_runs_notify(ctest_t *test) {
    CHECK_EQ_STR(test, money_system.subsystems[0].catalog->name, "money.money");
    CHECK_EQ_STR(test, money_system.subsystems[4].catalog->name, "money.books");
    CHECK_EQ_STR(test, outside_system.subsystems[0].catalog->name, "outside.icash");
    CHECK_EQ_STR(test, outside_system.subsystems[3].catalog->name, "outside.sync");
    CHECK_EQ_STR(test, front_system.subsystems[1].catalog->name, "front.notify");
    CHECK_EQ_U64(test, front_system.subsystems[1].instance_count, FRONT_NOTIFY_INSTANCES);
    CHECK_EQ_U64(test, front_system.shared_count, FRONT_SHARED_INSTANCES);
}

static void t_the_step_bounds_are_pinned_and_below_the_budgets(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK_EQ_U64(test, largest_bound(CLUB_VENUE), VENUE_BOUND);
    CHECK_EQ_U64(test, largest_bound(CLUB_MONEY), MONEY_BOUND);
    CHECK_EQ_U64(test, largest_bound(CLUB_OUTSIDE), OUTSIDE_BOUND);
    CHECK_EQ_U64(test, largest_bound(CLUB_FRONT), FRONT_BOUND);
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        CHECK(test, largest_bound(system) + EV_STEP_REFUSAL_BYTES <= club_application.systems[system]->step_bytes);
        CHECK(test, largest_bound(system) + EV_STEP_REFUSAL_BYTES > club_application.systems[system]->step_bytes / 2u);
    }
}

static void t_the_budgets_are_the_phase_4_ones(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, money_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, outside_system.step_bytes, 1048576);
    CHECK_EQ_U64(test, front_system.step_bytes, 2097152);
    CHECK_EQ_U64(test, venue_system.inbox_inputs, 5);
    CHECK_EQ_U64(test, money_system.inbox_inputs, 5);
    CHECK_EQ_U64(test, outside_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, front_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, venue_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, money_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, outside_system.inbox_bytes, 196608);
    CHECK_EQ_U64(test, front_system.inbox_bytes, 131072);
}

CTEST_SUITE("club_wiring",
            {"plan_need_equals_the_three_declared_sizes", t_plan_need_equals_the_three_declared_sizes},
            {"plan_sizes_are_pinned", t_plan_sizes_are_pinned},
            {"the_systems_are_venue_money_outside_and_front", t_the_systems_are_venue_money_outside_and_front},
            {"strict_wiring_check_finds_nothing", t_strict_wiring_check_finds_nothing},
            {"strict_plan_builds_in_both_modes", t_strict_plan_builds_in_both_modes},
            {"without_the_envelope_route_the_check_fails", t_without_the_envelope_route_the_check_fails},
            {"the_plan_without_the_envelope_route_is_refused_as_wiring",
             t_the_plan_without_the_envelope_route_is_refused_as_wiring},
            {"no_placeholder_is_left", t_no_placeholder_is_left},
            {"each_system_declares_its_catalogs_and_front_runs_notify",
             t_each_system_declares_its_catalogs_and_front_runs_notify},
            {"the_step_bounds_are_pinned_and_below_the_budgets", t_the_step_bounds_are_pinned_and_below_the_budgets},
            {"the_budgets_are_the_phase_4_ones", t_the_budgets_are_the_phase_4_ones})
