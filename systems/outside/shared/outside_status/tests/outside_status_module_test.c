#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

static const uint16_t expected_kinds[OUTSIDE_STATUS_FOLD_COUNT] = {
    EV_KIND_STARTED, ICASH_STARTED, ICASH_ENDED, SYNC_SIGNIN_FETCH_STATUS, D1_STARTED, D1_ENDED, VIVA_STARTED, VIVA_ENDED,
};

static const ev_entry *const expected_entries[OUTSIDE_STATUS_FOLD_COUNT] = {
    &ev_rt_started_entry, &icash_started_entry, &icash_ended_entry, &signin_fetch_status_entry,
    &d1_started_entry, &d1_ended_entry, &viva_started_entry, &viva_ended_entry,
};

static void t_the_module_is_named_outside_status_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, outside_status_module.name, "outside.status");
    CHECK_EQ_U64(test, outside_status_module.selector_count, 1);
    CHECK_EQ_STR(test, outside_status_module.selectors[0].name, "outside.status");
    CHECK_EQ_U64(test, outside_status_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, outside_status_module.selectors[0].bytes, OUTSIDE_STATUS_STATE_BYTES);
    CHECK_EQ_U64(test, outside_status_module.state_bytes, OUTSIDE_STATUS_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, outside_status_module.handler_count, 0);
    CHECK_EQ_U64(test, outside_status_module.read_count, 0);
    CHECK_EQ_U64(test, outside_status_module.slot_count, 0);
    CHECK_EQ_U64(test, outside_status_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_eight_entries_in_order(ctest_t *test) {
    const ev_selector *selector = &outside_status_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, OUTSIDE_STATUS_FOLD_COUNT);
    for (uint32_t index = 0; index < OUTSIDE_STATUS_FOLD_COUNT && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, expected_kinds[index]);
        CHECK(test, selector->folds[index].entry == expected_entries[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, outside_status_bench_open());
    CHECK(test, outside_status_bench_state() != NULL);
}

static void t_a_new_state_is_empty(ctest_t *test) {
    outside_status_line line;
    CHECK(test, outside_status_bench_open());
    for (unsigned adapter = 0; adapter < OUTSIDE_STATUS_ADAPTERS; adapter++) {
        CHECK(test, outside_status_line_of(outside_status_bench_state(), adapter, &line));
        CHECK_EQ_I64(test, line.last_ok_utc, 0);
        CHECK_EQ_I64(test, line.last_failure_utc, 0);
        CHECK_EQ_U64(test, line.last_outcome, 0);
        CHECK_EQ_U64(test, line.in_flight, 0);
        CHECK_EQ_U64(test, line.skipped_records, 0);
    }
}

static void t_the_adapter_slots_follow_the_old_registry_order(ctest_t *test) {
    CHECK_EQ_U64(test, OUTSIDE_STATUS_ICASH, 0);
    CHECK_EQ_U64(test, OUTSIDE_STATUS_ACCESS, 1);
    CHECK_EQ_U64(test, OUTSIDE_STATUS_D1, 2);
    CHECK_EQ_U64(test, OUTSIDE_STATUS_VIVA, 3);
    CHECK(test, outside_status_adapter_of(NULL, 0) == NULL);
    CHECK(test, outside_status_adapter_of(outside_status_bench_state(), OUTSIDE_STATUS_ADAPTERS) == NULL);
    CHECK(test, outside_status_adapter_of(outside_status_bench_state(), UINT32_MAX) == NULL);
}

static void t_the_line_of_an_unknown_adapter_is_unavailable(ctest_t *test) {
    outside_status_line line;
    CHECK(test, outside_status_bench_open());
    CHECK(test, !outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_ADAPTERS, &line));
    CHECK(test, !outside_status_line_of(NULL, 0, &line));
    CHECK(test, !outside_status_line_of(outside_status_bench_state(), 0, NULL));
}

CTEST_SUITE("outside_status_module",
    {"the_module_is_named_outside_status_and_holds_one_selector", t_the_module_is_named_outside_status_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_eight_entries_in_order", t_the_module_folds_the_eight_entries_in_order},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance},
    {"a_new_state_is_empty", t_a_new_state_is_empty},
    {"the_adapter_slots_follow_the_old_registry_order", t_the_adapter_slots_follow_the_old_registry_order},
    {"the_line_of_an_unknown_adapter_is_unavailable", t_the_line_of_an_unknown_adapter_is_unavailable})
