#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_bench.h"

static void t_the_module_is_named_money_ledger_shared_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, money_ledger_shared_module.name, "money.ledger_shared");
    CHECK_EQ_U64(test, money_ledger_shared_module.selector_count, 1);
    CHECK_EQ_STR(test, money_ledger_shared_module.selectors[0].name, "money.ledger_shared");
    CHECK_EQ_U64(test, money_ledger_shared_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, money_ledger_shared_module.selectors[0].bytes, LEDGER_SHARED_STATE_BYTES);
    CHECK_EQ_U64(test, money_ledger_shared_module.state_bytes, LEDGER_SHARED_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, money_ledger_shared_module.handler_count, 0);
    CHECK_EQ_U64(test, money_ledger_shared_module.read_count, 0);
    CHECK_EQ_U64(test, money_ledger_shared_module.slot_count, 0);
    CHECK_EQ_U64(test, money_ledger_shared_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_four_ledger_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[] = {MONEY_LEDGER_ENTRY_ADDED, MONEY_LEDGER_ENTRY_VOIDED, MONEY_LEDGER_COUNT_RECORDED,
                                     MONEY_LEDGER_REJECTED};
    static const ev_entry *const entries[] = {&money_ledger_entry_added_entry, &money_ledger_entry_voided_entry,
                                              &money_ledger_count_recorded_entry, &money_ledger_rejected_entry};
    const ev_selector *selector = &money_ledger_shared_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, 4);
    for (uint32_t index = 0; index < 4 && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry == entries[index]);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, ledger_bench_open());
    CHECK(test, ledger_bench_ledger() != NULL);
}

static void t_the_state_size_is_the_documented_one(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_ledger_shared_ledger), 1365024);
    CHECK_EQ_U64(test, sizeof(money_ledger_shared_state), 1365024);
    CHECK_EQ_U64(test, LEDGER_SHARED_TEXT_POOL, 1048576);
}

CTEST_SUITE("ledger_module",
    {"the_module_is_named_money_ledger_shared_and_holds_one_selector",
     t_the_module_is_named_money_ledger_shared_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_four_ledger_facts_in_order", t_the_module_folds_the_four_ledger_facts_in_order},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance},
    {"the_state_size_is_the_documented_one", t_the_state_size_is_the_documented_one})
