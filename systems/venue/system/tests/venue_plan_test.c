#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/system/tests/venue_bench.h"
#include "systems/venue/system/venue_system.h"

enum {
    PEOPLE_TICK_BOUND = 283504,
    RESERVATIONS_TICK_BOUND = 263208,
    ROUTED_REQUEST_BOUND = 836296,
    STARTED_BOUND = 546416,
    VERDICT_BOUND = 112,
    REFUSED_BOUND = 96,
    LARGEST_BOUND = ROUTED_REQUEST_BOUND,
    BOUND_STEP_BYTES = 1048576
};

static venue_bench bench;

static bool build_pair(void) {
    venue_bench_describe(&bench);
    return venue_bench_build(&bench, &bench.pair, EVWIRE_BENCH) == EVPLAN_OK;
}

static void check_own_address(ctest_t *test, const char *selector_name, uint16_t slot) {
    uint32_t bytes = 0;
    uint16_t selector;
    const declare_progress *progress;
    CHECK(test, build_pair());
    selector = evplan_selector_named(&bench.plan, VENUE_BENCH_VENUE, selector_name);
    CHECK(test, selector != EVPLAN_NONE);
    progress = evplan_state(&bench.plan, VENUE_BENCH_VENUE, selector, &bytes);
    CHECK_EQ_U64(test, bytes, sizeof(declare_progress));
    CHECK(test, progress != NULL);
    if (progress == NULL) return;
    CHECK_EQ_U64(test, progress->own.system, VENUE_BENCH_VENUE + 1u);
    CHECK_EQ_U64(test, progress->own.slot, slot);
}

static void t_declare_rows_own_address_matches_the_plan_for_people(ctest_t *test) {
    check_own_address(test, "people/declare.progress", VENUE_PEOPLE_SLOT);
}

static void t_declare_rows_own_address_matches_the_plan_for_reservations(ctest_t *test) {
    check_own_address(test, "reservations/declare.progress", VENUE_RESERVATIONS_SLOT);
}

static void check_unwrap(ctest_t *test, uint16_t subsystem, uint16_t asked) {
    const evplan_instance *instance;
    CHECK(test, build_pair());
    instance = venue_bench_find(&bench, subsystem, "call.unwrap_1");
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->slots[0], VENUE_FOREIGN_CALL_REQUEST_1);
    CHECK_EQ_U64(test, instance->slots[1], asked);
}

static void t_call_unwrap_1_of_people_resolves_the_foreign_request(ctest_t *test) {
    check_unwrap(test, 1, PEOPLE_CALL_ASKED);
}

static void t_call_unwrap_1_of_reservations_resolves_the_foreign_request(ctest_t *test) {
    check_unwrap(test, 2, RESERVATIONS_CALL_ASKED);
}

static void t_the_step_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_pair());
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, PEOPLE_CLOCK_TICK, false), PEOPLE_TICK_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, RESERVATIONS_CLOCK_TICK, false),
                 RESERVATIONS_TICK_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, VENUE_FOREIGN_CALL_REQUEST_1, true),
                 ROUTED_REQUEST_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, VENUE_FOREIGN_ENDPOINTS_VERDICT, true),
                 VERDICT_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, EV_KIND_STARTED, false), STARTED_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, EV_KIND_STEP_REFUSED, true), REFUSED_BOUND);
}

static uint64_t largest_bound(void) {
    uint64_t bound = evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, EV_KIND_STARTED, false);
    uint64_t routed = evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, VENUE_FOREIGN_CALL_REQUEST_1, true);
    if (routed > bound) bound = routed;
    for (uint16_t index = 0; index < venue_system.input_count; index++) {
        uint64_t input = evplan_step_bound(&bench.plan, VENUE_BENCH_VENUE, venue_system.inputs[index].kind, false);
        if (input > bound) bound = input;
    }
    return bound;
}

static void t_the_routed_request_is_the_largest_bound(ctest_t *test) {
    CHECK(test, build_pair());
    CHECK_EQ_U64(test, largest_bound(), LARGEST_BOUND);
}

static void t_the_bound_with_a_refusal_is_below_step_bytes(ctest_t *test) {
    CHECK(test, build_pair());
    CHECK(test, largest_bound() + EV_STEP_REFUSAL_BYTES <= venue_system.step_bytes);
    CHECK_EQ_U64(test, evplan_step_bytes(&bench.plan, VENUE_BENCH_VENUE), venue_system.step_bytes);
}

static void t_the_power_of_two_above_the_bound_is_one_mebibyte(ctest_t *test) {
    uint64_t need;
    uint64_t power = 1;
    CHECK(test, build_pair());
    need = largest_bound() + EV_STEP_REFUSAL_BYTES;
    while (power < need) power *= 2u;
    CHECK_EQ_U64(test, power, BOUND_STEP_BYTES);
    CHECK_EQ_U64(test, venue_system.step_bytes, power);
}

CTEST_SUITE("venue_plan",
            {"declare_rows_own_address_matches_the_plan_for_people", t_declare_rows_own_address_matches_the_plan_for_people},
            {"declare_rows_own_address_matches_the_plan_for_reservations",
             t_declare_rows_own_address_matches_the_plan_for_reservations},
            {"call_unwrap_1_of_people_resolves_the_foreign_request", t_call_unwrap_1_of_people_resolves_the_foreign_request},
            {"call_unwrap_1_of_reservations_resolves_the_foreign_request",
             t_call_unwrap_1_of_reservations_resolves_the_foreign_request},
            {"the_step_bounds_are_pinned", t_the_step_bounds_are_pinned},
            {"the_routed_request_is_the_largest_bound", t_the_routed_request_is_the_largest_bound},
            {"the_bound_with_a_refusal_is_below_step_bytes", t_the_bound_with_a_refusal_is_below_step_bytes},
            {"the_power_of_two_above_the_bound_is_one_mebibyte", t_the_power_of_two_above_the_bound_is_one_mebibyte})
