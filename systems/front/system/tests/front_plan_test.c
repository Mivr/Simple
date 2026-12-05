#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/tests/front_rig.h"

enum { KINDS = 512, REFS = 1024, INSTANCES = 32, MEASURED_BOUND = 1916000 };

static evplan plan;
static evwire_report report;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];

static evplan_rc build_plan(void) {
    evplan_args args = {.application = &rig_application, .mode = EVWIRE_STRICT,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    return evplan_build(&plan, &args, &report);
}

static uint64_t larger(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t largest_input_bound(void) {
    uint64_t bound = evplan_step_bound(&plan, RIG_FRONT, EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < front_system.input_count; index++) {
        bound = larger(bound, evplan_step_bound(&plan, RIG_FRONT, front_system.inputs[index].kind, false));
    }
    return bound;
}

static uint64_t largest_routed_bound(void) {
    uint64_t bound = evplan_step_bound(&plan, RIG_FRONT, EV_KIND_STEP_REFUSED, true);
    for (uint16_t index = 0; index < rig_application.route_count; index++) {
        const ev_route *route = &rig_application.routes[index];
        if (route->into == RIG_FRONT) bound = larger(bound, evplan_step_bound(&plan, RIG_FRONT, route->into_kind, true));
    }
    return bound;
}

static uint64_t front_bound(void) {
    return larger(largest_input_bound(), largest_routed_bound());
}

static void t_the_strict_plan_builds_with_front_as_system_4(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, evplan_system_count(&plan), 4);
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, RIG_FRONT + 1u);
}

static void t_the_measured_step_bound_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, front_bound(), MEASURED_BOUND);
}

static void t_the_clock_tick_bound_is_the_largest(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(&plan, RIG_FRONT, MCP_CLOCK_TICK, false), front_bound());
}

static void t_the_step_bytes_are_the_power_of_two_above_the_bound(ctest_t *test) {
    uint64_t bound = 0;
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    bound = front_bound() + EV_STEP_REFUSAL_BYTES;
    CHECK(test, bound <= front_system.step_bytes);
    CHECK(test, bound > front_system.step_bytes / 2u);
    CHECK_EQ_U64(test, evplan_step_bytes(&plan, RIG_FRONT), front_system.step_bytes);
}

CTEST_SUITE("front_plan",
            {"the_strict_plan_builds_with_front_as_system_4", t_the_strict_plan_builds_with_front_as_system_4},
            {"the_measured_step_bound_is_pinned", t_the_measured_step_bound_is_pinned},
            {"the_clock_tick_bound_is_the_largest", t_the_clock_tick_bound_is_the_largest},
            {"the_step_bytes_are_the_power_of_two_above_the_bound",
             t_the_step_bytes_are_the_power_of_two_above_the_bound})
