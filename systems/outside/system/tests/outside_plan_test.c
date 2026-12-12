#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/system/tests/outside_bench.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

static outside_bench bench;

static bool build_strict(void) {
    outside_bench_describe(&bench);
    return outside_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static void t_declare_rows_own_address_matches_the_plan_for_sync(ctest_t *test) {
    uint32_t bytes = 0;
    uint16_t selector;
    const declare_progress *progress;
    CHECK(test, build_strict());
    selector = evplan_selector_named(&bench.plan, OUTSIDE_BENCH_OUTSIDE, "sync/declare.progress");
    CHECK(test, selector != EVPLAN_NONE);
    progress = evplan_state(&bench.plan, OUTSIDE_BENCH_OUTSIDE, selector, &bytes);
    CHECK_EQ_U64(test, bytes, sizeof(declare_progress));
    CHECK(test, progress != NULL);
    if (progress == NULL) return;
    CHECK_EQ_U64(test, progress->own.system, OUTSIDE_BENCH_OUTSIDE + 1u);
    CHECK_EQ_U64(test, progress->own.slot, OUTSIDE_SYNC_SLOT);
}

static void t_call_unwrap_3_resolves_the_foreign_request(ctest_t *test) {
    const evplan_instance *instance;
    CHECK(test, build_strict());
    instance = outside_bench_find(&bench, 3, "call.unwrap_3");
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->slots[0], OUTSIDE_FOREIGN_CALL_REQUEST_3);
    CHECK_EQ_U64(test, instance->slots[1], SYNC_CALL_ASKED);
}

static void check_run_wanted(ctest_t *test, uint16_t subsystem, const char *module) {
    const evplan_instance *instance;
    CHECK(test, build_strict());
    instance = outside_bench_find(&bench, subsystem, module);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->slots[0], SYNC_RUN_WANTED);
}

static void t_the_run_wanted_bind_reaches_icash_sync(ctest_t *test) {
    check_run_wanted(test, 0, "icash.sync");
}

static void t_the_run_wanted_bind_reaches_d1_sync(ctest_t *test) {
    check_run_wanted(test, 1, "d1.sync");
}

static void t_the_run_wanted_bind_reaches_viva_sync(ctest_t *test) {
    check_run_wanted(test, 2, "viva.sync");
}

static void t_the_run_wanted_is_folded_by_three_syncs_and_wakes_viva_and_d1(ctest_t *test) {
    const evplan_kind *kind;
    CHECK(test, build_strict());
    kind = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_OUTSIDE, SYNC_RUN_WANTED);
    CHECK(test, kind != NULL);
    if (kind == NULL) return;
    CHECK_EQ_U64(test, kind->handler_count, 2);
    CHECK_EQ_U64(test, kind->fold_count, 3);
}

static void t_the_sync_tick_is_handled_by_declare_rows_alone(ctest_t *test) {
    const evplan_kind *kind;
    CHECK(test, build_strict());
    kind = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_OUTSIDE, SYNC_CLOCK_TICK);
    CHECK(test, kind != NULL);
    if (kind == NULL) return;
    CHECK_EQ_U64(test, kind->handler_count, 1);
    CHECK_EQ_U64(test, kind->fold_count, 1);
}

static void t_the_three_requests_are_emitted_and_no_outlet_is_routed(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t index = 0; index < outside_system.outlet_count; index++) {
        const evplan_kind *kind = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_OUTSIDE, outside_system.outlets[index].kind);
        CHECK(test, kind != NULL);
        if (kind == NULL) continue;
        CHECK(test, (kind->flags & EVPLAN_OUTLET) != 0);
        CHECK(test, index >= 3 || (kind->flags & EVPLAN_EMITTED) != 0);
        CHECK_EQ_U64(test, kind->target_count, 0);
    }
}

CTEST_SUITE("outside_plan",
            {"declare_rows_own_address_matches_the_plan_for_sync", t_declare_rows_own_address_matches_the_plan_for_sync},
            {"call_unwrap_3_resolves_the_foreign_request", t_call_unwrap_3_resolves_the_foreign_request},
            {"the_run_wanted_bind_reaches_icash_sync", t_the_run_wanted_bind_reaches_icash_sync},
            {"the_run_wanted_bind_reaches_d1_sync", t_the_run_wanted_bind_reaches_d1_sync},
            {"the_run_wanted_bind_reaches_viva_sync", t_the_run_wanted_bind_reaches_viva_sync},
            {"the_run_wanted_is_folded_by_three_syncs_and_wakes_viva_and_d1", t_the_run_wanted_is_folded_by_three_syncs_and_wakes_viva_and_d1},
            {"the_sync_tick_is_handled_by_declare_rows_alone", t_the_sync_tick_is_handled_by_declare_rows_alone},
            {"the_three_requests_are_emitted_and_no_outlet_is_routed", t_the_three_requests_are_emitted_and_no_outlet_is_routed})
