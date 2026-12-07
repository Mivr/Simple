#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static void t_the_module_is_named_money_invoices_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, money_invoices_module.name, "money.invoices");
    CHECK_EQ_U64(test, money_invoices_module.selector_count, 1);
    CHECK_EQ_STR(test, money_invoices_module.selectors[0].name, "money.invoices");
    CHECK_EQ_U64(test, money_invoices_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, money_invoices_module.selectors[0].bytes, MONEY_INVOICES_SLICE_BYTES);
    CHECK_EQ_U64(test, money_invoices_module.state_bytes, MONEY_INVOICES_SLICE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, money_invoices_module.handler_count, 0);
    CHECK_EQ_U64(test, money_invoices_module.read_count, 0);
    CHECK_EQ_U64(test, money_invoices_module.slot_count, 0);
    CHECK_EQ_U64(test, money_invoices_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_seven_invoice_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[] = {INVOICES_FILE_ADDED, INVOICES_READING_SET, INVOICES_CORRECTED, INVOICES_TEXT_SET,
                                     INVOICES_MARKED, INVOICES_PAYMENT_SET, INVOICES_REJECTED};
    const ev_selector *selector = &money_invoices_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, 7);
    for (uint32_t index = 0; index < 7 && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_record_keeps_the_old_layout_and_adds_its_text_references(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(money_invoices_record, eik), 91);
    CHECK_EQ_U64(test, offsetof(money_invoices_record, bic), 104);
    CHECK_EQ_U64(test, offsetof(money_invoices_record, review), 132);
    CHECK_EQ_U64(test, offsetof(money_invoices_record, text), 136);
    CHECK_EQ_U64(test, sizeof(money_invoices_record), 192);
    CHECK_EQ_U64(test, sizeof(money_invoices_iban), 36);
    CHECK_EQ_U64(test, sizeof(money_invoices_text), 8);
}

static void t_the_texts_live_in_a_pool_smaller_than_the_old_one(ctest_t *test) {
    CHECK_EQ_U64(test, MONEY_INVOICES_CAP, 8192);
    CHECK_EQ_U64(test, MONEY_INVOICES_IBANS_CAP, 1024);
    CHECK_EQ_U64(test, sizeof(((money_invoices_slice *)0)->pool), 524288);
    CHECK_EQ_U64(test, MONEY_INVOICES_OLD_POOL_BYTES, 1572864);
    CHECK_EQ_U64(test, sizeof(money_invoices_slice), 2134048);
    CHECK_EQ_U64(test, MONEY_INVOICES_OLD_STATE_BYTES, 1150992 + 2031632);
    CHECK(test, sizeof(money_invoices_slice) < MONEY_INVOICES_OLD_STATE_BYTES);
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK(test, bench_slice() != NULL);
}

CTEST_SUITE("money_invoices_module",
    {"the_module_is_named_money_invoices_and_holds_one_selector",
     t_the_module_is_named_money_invoices_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_seven_invoice_facts_in_order", t_the_module_folds_the_seven_invoice_facts_in_order},
    {"the_record_keeps_the_old_layout_and_adds_its_text_references",
     t_the_record_keeps_the_old_layout_and_adds_its_text_references},
    {"the_texts_live_in_a_pool_smaller_than_the_old_one", t_the_texts_live_in_a_pool_smaller_than_the_old_one},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance})
