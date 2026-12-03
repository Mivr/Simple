#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

static void t_the_module_is_named_venue_money_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, venue_money_module.name, "venue.money");
    CHECK_EQ_U64(test, venue_money_module.selector_count, 1);
    CHECK_EQ_STR(test, venue_money_module.selectors[0].name, "venue.money");
    CHECK_EQ_U64(test, venue_money_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, venue_money_module.selectors[0].bytes, VENUE_MONEY_STATE_BYTES);
    CHECK_EQ_U64(test, venue_money_module.state_bytes, VENUE_MONEY_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, venue_money_module.handler_count, 0);
    CHECK_EQ_U64(test, venue_money_module.read_count, 0);
    CHECK_EQ_U64(test, venue_money_module.slot_count, 0);
    CHECK_EQ_U64(test, venue_money_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_two_foreign_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[] = {VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET};
    const ev_selector *selector = &venue_money_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, 2);
    for (uint32_t index = 0; index < 2 && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
    CHECK(test, selector->folds[0].entry == &money_sales_night_figures_entry);
    CHECK(test, selector->folds[1].entry == &books_fiscal_device_set_entry);
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, venue_money_bench_open());
    CHECK(test, venue_money_bench_money() != NULL);
}

CTEST_SUITE("venue_money_module",
    {"the_module_is_named_venue_money_and_holds_one_selector", t_the_module_is_named_venue_money_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_two_foreign_facts_in_order", t_the_module_folds_the_two_foreign_facts_in_order},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance})
