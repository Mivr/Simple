#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

static void t_the_module_is_named_money_bank_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, money_bank_module.name, "money.bank");
    CHECK_EQ_U64(test, money_bank_module.selector_count, 1);
    CHECK_EQ_STR(test, money_bank_module.selectors[0].name, "money.bank");
    CHECK_EQ_U64(test, money_bank_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, money_bank_module.selectors[0].bytes, MONEY_BANK_STATE_BYTES);
    CHECK_EQ_U64(test, money_bank_module.state_bytes, MONEY_BANK_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, money_bank_module.handler_count, 0);
    CHECK_EQ_U64(test, money_bank_module.read_count, 0);
    CHECK_EQ_U64(test, money_bank_module.slot_count, 0);
    CHECK_EQ_U64(test, money_bank_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_seven_external_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[] = {BANK_CARDPAY_SALE_SET, BANK_CARDPAY_TAKEN_UP_TO, BANK_CARDPAY_REJECTED,
                                     BANK_PAYREQ_ADDED, BANK_PAYREQ_PAYMENT_MARKED, BANK_PAYREQ_CANCEL_RECORDED,
                                     BANK_PAYREQ_REJECTED};
    const ev_selector *selector = &money_bank_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, 7);
    for (uint32_t index = 0; index < 7 && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_module_folds_no_internal_fact_of_the_catalog(ctest_t *test) {
    const ev_selector *selector = &money_bank_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        CHECK(test, selector->folds[index].kind != BANK_PAYREQ_REASON_SET);
        CHECK(test, selector->folds[index].kind != BANK_WALLET_REJECTED);
    }
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, money_bank_bench_open());
    CHECK(test, money_bank_bench_bank() != NULL);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_nights + money_bank_bench_bank()->n_requests, 0);
}

CTEST_SUITE("money_bank_module",
    {"the_module_is_named_money_bank_and_holds_one_selector", t_the_module_is_named_money_bank_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_seven_external_facts_in_order", t_the_module_folds_the_seven_external_facts_in_order},
    {"the_module_folds_no_internal_fact_of_the_catalog", t_the_module_folds_no_internal_fact_of_the_catalog},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance})
