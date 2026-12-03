#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static void t_the_module_is_named_outside_money_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, outside_money_module.name, "outside.money");
    CHECK_EQ_U64(test, outside_money_module.selector_count, 1);
    CHECK_EQ_STR(test, outside_money_module.selectors[0].name, "outside.money");
    CHECK_EQ_U64(test, outside_money_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, outside_money_module.selectors[0].bytes, OUTSIDE_MONEY_STATE_BYTES);
    CHECK_EQ_U64(test, outside_money_module.state_bytes, OUTSIDE_MONEY_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, outside_money_module.handler_count, 0);
    CHECK_EQ_U64(test, outside_money_module.read_count, 0);
    CHECK_EQ_U64(test, outside_money_module.slot_count, 0);
    CHECK_EQ_U64(test, outside_money_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_copied_facts_in_kind_order(ctest_t *test) {
    const ev_selector *selector = &outside_money_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, BENCH_FACT_COUNT);
    for (uint32_t index = 0; index < BENCH_FACT_COUNT && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, outside_money_bench_kind(index));
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
    CHECK_EQ_U64(test, selector->folds[BENCH_FIRST_ITEM - 1u].kind, OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET);
    CHECK_EQ_U64(test, selector->folds[BENCH_FACT_COUNT - 1u].kind, OUTSIDE_FOREIGN_POS_ITEM_DROPPED);
}

static void t_the_parts_lie_side_by_side(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(outside_money_money, pos), 0);
    CHECK_EQ_U64(test, offsetof(outside_money_money, sales), OUTSIDE_MONEY_POS_BYTES);
    CHECK_EQ_U64(test, offsetof(outside_money_money, card), OUTSIDE_MONEY_POS_BYTES + OUTSIDE_MONEY_SALES_BYTES);
    CHECK_EQ_U64(test, offsetof(outside_money_money, wallet),
                 OUTSIDE_MONEY_POS_BYTES + OUTSIDE_MONEY_SALES_BYTES + OUTSIDE_MONEY_CARD_BYTES);
    CHECK_EQ_U64(test, sizeof(money_sales_receipt), 40);
    CHECK_EQ_U64(test, sizeof(bank_wallet_balance), 48);
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    CHECK(test, outside_money_bench_state() != NULL);
}

static void t_a_new_state_is_empty(ctest_t *test) {
    uint32_t open[4];
    CHECK(test, outside_money_bench_open());
    const outside_money_money *state = outside_money_bench_state();
    CHECK_EQ_U64(test, outside_money_next_waiting(state, 0), 0);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state, 0), 0);
    CHECK_EQ_U64(test, outside_money_open_receipts(state, open, 4), 0);
    CHECK_EQ_I64(test, outside_money_sales_taken_up_to(state), 0);
    CHECK_EQ_I64(test, outside_money_card_newest_utc(state), 0);
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(state), 0);
    CHECK(test, outside_money_wallet_primary(state, BENCH_EUR) == NULL);
    CHECK_EQ_I64(test, outside_money_wallet_newest_txn_utc(state), 0);
}

static void t_every_selector_treats_null_as_empty(ctest_t *test) {
    uint32_t open[4], waiting = 9, failed = 9;
    outside_money_change_info info;
    outside_money_push push;
    CHECK_EQ_U64(test, outside_money_next_waiting(NULL, 0), 0);
    CHECK(test, !outside_money_change_get(NULL, 1, &info));
    CHECK(test, !outside_money_category_push(NULL, 1, &push));
    CHECK_EQ_U64(test, outside_money_category_next_waiting(NULL, 0), 0);
    outside_money_change_counts(NULL, &waiting, &failed);
    CHECK_EQ_U64(test, waiting + failed, 0);
    waiting = 9;
    failed = 9;
    outside_money_category_change_counts(NULL, &waiting, &failed);
    CHECK_EQ_U64(test, waiting + failed, 0);
    CHECK(test, outside_money_receipt(NULL, 1) == NULL);
    CHECK_EQ_U64(test, outside_money_open_receipts(NULL, open, 4), 0);
    CHECK_EQ_I64(test, outside_money_sales_taken_up_to(NULL), 0);
    CHECK_EQ_I64(test, outside_money_card_newest_utc(NULL), 0);
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(NULL), 0);
    CHECK(test, outside_money_wallet_primary(NULL, BENCH_EUR) == NULL);
    CHECK_EQ_I64(test, outside_money_wallet_newest_txn_utc(NULL), 0);
}

CTEST_SUITE("outside_money_module",
    {"the_module_is_named_outside_money_and_holds_one_selector", t_the_module_is_named_outside_money_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_copied_facts_in_kind_order", t_the_module_folds_the_copied_facts_in_kind_order},
    {"the_parts_lie_side_by_side", t_the_parts_lie_side_by_side},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance},
    {"a_new_state_is_empty", t_a_new_state_is_empty},
    {"every_selector_treats_null_as_empty", t_every_selector_treats_null_as_empty})
