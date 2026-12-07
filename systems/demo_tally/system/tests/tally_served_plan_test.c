#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/system/tests/served_bench.h"

static served_bench bench;

static bool build_pair(void) {
    served_bench_describe(&bench);
    return tally_served_bench_build(&bench, &bench.pair, EVWIRE_BENCH) == EVPLAN_OK;
}

static void t_declare_rows_own_address_matches_the_plan(ctest_t *test) {
    uint32_t bytes = 0;
    uint16_t selector;
    const declare_progress *progress;
    CHECK(test, build_pair());
    selector = evplan_selector_named(&bench.plan, SERVED_BENCH_TALLY, "declare.progress");
    CHECK(test, selector != EVPLAN_NONE);
    progress = evplan_state(&bench.plan, SERVED_BENCH_TALLY, selector, &bytes);
    CHECK_EQ_U64(test, bytes, sizeof(declare_progress));
    CHECK(test, progress != NULL);
    if (progress == NULL) return;
    CHECK_EQ_U64(test, progress->own.system, SERVED_BENCH_TALLY + 1);
    CHECK_EQ_U64(test, progress->own.slot, 1);
}

static void t_call_unwrap_2_resolves_the_foreign_request(ctest_t *test) {
    const evplan_instance *instance;
    CHECK(test, build_pair());
    instance = evplan_instance_at(&bench.plan, SERVED_BENCH_TALLY, 2);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_STR(test, instance->module->name, "call.unwrap_2");
    CHECK_EQ_U64(test, instance->slots[0], TALLY_FOREIGN_CALL_REQUEST_2);
    CHECK_EQ_U64(test, instance->slots[1], COUNTS_CALL_ASKED);
}

static void t_the_step_bound_of_a_routed_envelope_is_within_step_bytes(ctest_t *test) {
    uint64_t bound;
    CHECK(test, build_pair());
    bound = evplan_step_bound(&bench.plan, SERVED_BENCH_TALLY, TALLY_FOREIGN_CALL_REQUEST_2, true);
    CHECK(test, bound > 0);
    CHECK(test, bound < 524288);
}

static void t_the_clock_tick_input_has_a_bound_within_step_bytes(ctest_t *test) {
    uint64_t bound;
    CHECK(test, build_pair());
    bound = evplan_step_bound(&bench.plan, SERVED_BENCH_TALLY, COUNTS_CLOCK_TICK, false);
    CHECK(test, bound > 0);
    CHECK(test, bound < 524288);
}

CTEST_SUITE("tally_served_plan",
            {"declare_rows_own_address_matches_the_plan", t_declare_rows_own_address_matches_the_plan},
            {"call_unwrap_2_resolves_the_foreign_request", t_call_unwrap_2_resolves_the_foreign_request},
            {"the_step_bound_of_a_routed_envelope_is_within_step_bytes",
             t_the_step_bound_of_a_routed_envelope_is_within_step_bytes},
            {"the_clock_tick_input_has_a_bound_within_step_bytes",
             t_the_clock_tick_input_has_a_bound_within_step_bytes})
