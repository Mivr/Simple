#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/system/tests/outside_bench.h"

static outside_bench bench;

static ev_route kept[OUTSIDE_BENCH_ROUTES];

static void t_the_system_builds_strict(ctest_t *test) {
    outside_bench_describe(&bench);
    CHECK_EQ_U64(test, outside_bench_build(&bench, EVWIRE_STRICT), EVPLAN_OK);
    CHECK(test, bench.plan.built);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), OUTSIDE_BENCH_SYSTEMS);
    CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, OUTSIDE_BENCH_OUTSIDE), 20);
}

static void t_the_system_builds_in_bench_mode(ctest_t *test) {
    outside_bench_describe(&bench);
    CHECK_EQ_U64(test, outside_bench_build(&bench, EVWIRE_BENCH), EVPLAN_OK);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_OK);
}

static void t_outside_alone_builds_in_bench_mode_only(ctest_t *test) {
    outside_bench_describe(&bench);
    bench.application.system_count = 1;
    bench.application.systems = &bench.systems[OUTSIDE_BENCH_OUTSIDE];
    bench.application.route_count = 0;
    CHECK_EQ_U64(test, outside_bench_build(&bench, EVWIRE_BENCH), EVPLAN_OK);
    CHECK(test, outside_bench_build(&bench, EVWIRE_STRICT) != EVPLAN_OK);
}

static bool strict_without(uint16_t removed) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < OUTSIDE_BENCH_ROUTES; index++) {
        if (index != removed) kept[count++] = outside_bench_routes[index];
    }
    bench.application.routes = kept;
    bench.application.route_count = count;
    return outside_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static uint16_t route_of(uint16_t from_kind) {
    for (uint16_t index = 0; index < OUTSIDE_BENCH_ROUTES; index++) {
        if (outside_bench_routes[index].from_kind == from_kind) return index;
    }
    return OUTSIDE_BENCH_ROUTES;
}

static void t_a_route_removed_fails_the_strict_build(ctest_t *test) {
    uint16_t unreported = route_of(SYNC_DECLARE_ROW);
    outside_bench_describe(&bench);
    CHECK(test, unreported < OUTSIDE_BENCH_ROUTES);
    for (uint16_t index = 0; index < OUTSIDE_BENCH_ROUTES; index++) {
        if (index != unreported) CHECK(test, !strict_without(index));
    }
}

static void t_a_missing_declare_row_route_is_not_reported_by_strict_wiring(ctest_t *test) {
    outside_bench_describe(&bench);
    CHECK(test, strict_without(route_of(SYNC_DECLARE_ROW)));
}

static bool has_route_of(uint16_t kind) {
    for (uint16_t index = 0; index < OUTSIDE_BENCH_ROUTES; index++) {
        const ev_route *route = &outside_bench_routes[index];
        if ((route->from == OUTSIDE_BENCH_OUTSIDE && route->from_kind == kind) ||
            (route->into == OUTSIDE_BENCH_OUTSIDE && route->into_kind == kind)) {
            return true;
        }
    }
    return false;
}

static void t_every_foreign_kind_has_a_route_but_the_two_never_emitted(ctest_t *test) {
    uint16_t missing = 0;
    for (uint16_t index = 0; index < outside_foreign.entry_count; index++) {
        uint16_t kind = OUTSIDE_FOREIGN_SCOPE * EV_SCOPE_KINDS + index;
        if (has_route_of(kind)) continue;
        missing++;
        CHECK(test, kind == OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT || kind == OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES);
    }
    CHECK_EQ_U64(test, missing, 2);
}

static void t_every_route_is_between_outside_and_another_system(ctest_t *test) {
    for (uint16_t index = 0; index < OUTSIDE_BENCH_ROUTES; index++) {
        const ev_route *route = &outside_bench_routes[index];
        CHECK(test, (route->from == OUTSIDE_BENCH_OUTSIDE) != (route->into == OUTSIDE_BENCH_OUTSIDE));
    }
}

CTEST_SUITE("outside_wiring",
            {"the_system_builds_strict", t_the_system_builds_strict},
            {"the_system_builds_in_bench_mode", t_the_system_builds_in_bench_mode},
            {"outside_alone_builds_in_bench_mode_only", t_outside_alone_builds_in_bench_mode_only},
            {"a_route_removed_fails_the_strict_build", t_a_route_removed_fails_the_strict_build},
            {"a_missing_declare_row_route_is_not_reported_by_strict_wiring",
             t_a_missing_declare_row_route_is_not_reported_by_strict_wiring},
            {"every_foreign_kind_has_a_route_but_the_two_never_emitted",
             t_every_foreign_kind_has_a_route_but_the_two_never_emitted},
            {"every_route_is_between_outside_and_another_system", t_every_route_is_between_outside_and_another_system})
