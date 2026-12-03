#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static void t_the_module_is_named_money_venue_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, money_venue_module.name, "money.venue");
    CHECK_EQ_U64(test, money_venue_module.selector_count, 1);
    CHECK_EQ_STR(test, money_venue_module.selectors[0].name, "money.venue");
    CHECK_EQ_U64(test, money_venue_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, money_venue_module.selectors[0].bytes, MONEY_VENUE_STATE_BYTES);
    CHECK_EQ_U64(test, money_venue_module.state_bytes, MONEY_VENUE_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, money_venue_module.handler_count, 0);
    CHECK_EQ_U64(test, money_venue_module.read_count, 0);
    CHECK_EQ_U64(test, money_venue_module.slot_count, 0);
    CHECK_EQ_U64(test, money_venue_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_fourteen_foreign_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[BENCH_FACT_COUNT] = {
        MONEY_FOREIGN_CALENDAR_EVENT_SET, MONEY_FOREIGN_CALENDAR_EVENT_NAMED, MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED,
        MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, MONEY_FOREIGN_PEOPLE_ADDED,
        MONEY_FOREIGN_PEOPLE_NAMED, MONEY_FOREIGN_PEOPLE_EMAIL_SET, MONEY_FOREIGN_PEOPLE_REMOVED,
        MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET,
        MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED,
        MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN};
    const ev_selector *selector = &money_venue_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, BENCH_FACT_COUNT);
    for (uint32_t index = 0; index < BENCH_FACT_COUNT && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_state() != NULL);
}

static void t_a_new_state_is_empty(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_U64(test, money_venue_person_count(money_venue_bench_state()), 0);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 0);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_events, 0);
    CHECK(test, money_venue_event_at(money_venue_bench_state(), 0) == NULL);
}

CTEST_SUITE("money_venue_module",
    {"the_module_is_named_money_venue_and_holds_one_selector", t_the_module_is_named_money_venue_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_fourteen_foreign_facts_in_order", t_the_module_folds_the_fourteen_foreign_facts_in_order},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance},
    {"a_new_state_is_empty", t_a_new_state_is_empty})
