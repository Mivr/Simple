#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static void t_the_module_is_named_outside_venue_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, outside_venue_module.name, "outside.venue");
    CHECK_EQ_U64(test, outside_venue_module.selector_count, 1);
    CHECK_EQ_STR(test, outside_venue_module.selectors[0].name, "outside.venue");
    CHECK_EQ_U64(test, outside_venue_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, outside_venue_module.selectors[0].bytes, OUTSIDE_VENUE_STATE_BYTES);
    CHECK_EQ_U64(test, outside_venue_module.state_bytes, OUTSIDE_VENUE_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, outside_venue_module.handler_count, 0);
    CHECK_EQ_U64(test, outside_venue_module.read_count, 0);
    CHECK_EQ_U64(test, outside_venue_module.slot_count, 0);
    CHECK_EQ_U64(test, outside_venue_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_thirteen_foreign_facts_in_order(ctest_t *test) {
    const ev_selector *selector = &outside_venue_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, BENCH_FACT_COUNT);
    for (uint32_t index = 0; index < BENCH_FACT_COUNT && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, OUTSIDE_FOREIGN_CALENDAR_EVENT_SET + index);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
        CHECK(test, outside_foreign.entries[index + 2u] == selector->folds[index].entry);
    }
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_state() != NULL);
}

static void t_a_new_state_is_empty(ctest_t *test) {
    outside_venue_tally tally;
    CHECK(test, outside_venue_bench_open());
    outside_venue_counts(outside_venue_bench_state(), &tally);
    CHECK_EQ_U64(test, tally.records + tally.waiting + tally.failed + tally.bookings_waiting, 0);
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_events, 0);
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_series, 0);
    CHECK_EQ_U64(test, outside_venue_bench_state()->reservations.used, 0);
    CHECK(test, outside_venue_event_at(outside_venue_bench_state(), 0) == NULL);
    CHECK(test, outside_venue_record_at(outside_venue_bench_state(), 0) == NULL);
    CHECK(test, outside_venue_series_at(outside_venue_bench_state(), 0) == NULL);
}

CTEST_SUITE("outside_venue_module",
    {"the_module_is_named_outside_venue_and_holds_one_selector", t_the_module_is_named_outside_venue_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_thirteen_foreign_facts_in_order", t_the_module_folds_the_thirteen_foreign_facts_in_order},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance},
    {"a_new_state_is_empty", t_a_new_state_is_empty})
