#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

static void t_the_module_is_named_money_sales_shared_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, money_sales_shared_module.name, "money.sales_shared");
    CHECK_EQ_U64(test, money_sales_shared_module.selector_count, 1);
    CHECK_EQ_STR(test, money_sales_shared_module.selectors[0].name, "money.sales_shared");
    CHECK_EQ_U64(test, money_sales_shared_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, money_sales_shared_module.selectors[0].bytes, MONEY_SALES_SHARED_STATE_BYTES);
    CHECK_EQ_U64(test, money_sales_shared_module.state_bytes, MONEY_SALES_SHARED_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, money_sales_shared_module.handler_count, 0);
    CHECK_EQ_U64(test, money_sales_shared_module.read_count, 0);
    CHECK_EQ_U64(test, money_sales_shared_module.slot_count, 0);
    CHECK_EQ_U64(test, money_sales_shared_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_five_sales_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[] = {MONEY_SALES_RECEIPT_SET, MONEY_SALES_NIGHT_TOTALS_SET,
                                     MONEY_SALES_NIGHT_TOTALS_DROPPED, MONEY_SALES_TAKEN_UP_TO, MONEY_SALES_REJECTED};
    const ev_selector *selector = &money_sales_shared_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, 5);
    for (uint32_t index = 0; index < 5 && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_state_keeps_the_layout_of_the_old_slice(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_shared_night), 640);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, split), 96);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, hours), 256);
    CHECK_EQ_U64(test, sizeof(money_sales_shared_kept), 40);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, kept), 655360);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, taken_up_to_utc), 819200);
    CHECK_EQ_U64(test, sizeof(money_sales_shared_sales), 819232);
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK(test, bench_sales() != NULL);
}

CTEST_SUITE("money_sales_shared_module",
    {"the_module_is_named_money_sales_shared_and_holds_one_selector",
     t_the_module_is_named_money_sales_shared_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_five_sales_facts_in_order", t_the_module_folds_the_five_sales_facts_in_order},
    {"the_state_keeps_the_layout_of_the_old_slice", t_the_state_keeps_the_layout_of_the_old_slice},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance})
