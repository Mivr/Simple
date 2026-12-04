#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

static void t_the_module_declares_its_handler_reads_and_scratch(ctest_t *test) {
    const ev_module *module = &view_list_module;
    CHECK_EQ_STR(test, module->name, "invoices.view_list");
    CHECK_EQ_U64(test, module->handler_count, 1);
    CHECK_EQ_U64(test, module->handlers[0].kind, INVOICES_ANSWERED_LIST);
    CHECK_EQ_U64(test, module->handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, module->handlers[0].emits[0].kind, INVOICES_CALL_REPLY);
    CHECK_EQ_U64(test, module->handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, module->read_count, 4);
    CHECK_EQ_STR(test, module->reads[0].selector, "money.invoices");
    CHECK_EQ_STR(test, module->reads[1].selector, "money.ledger_shared");
    CHECK_EQ_STR(test, module->reads[2].selector, "money.bank");
    CHECK_EQ_STR(test, module->reads[3].selector, "money.venue");
    CHECK_EQ_U64(test, module->scratch_bytes, sizeof(view_list_scratch));
    CHECK_EQ_U64(test, module->state_bytes, 0);
    CHECK_EQ_U64(test, module->selector_count, 0);
}

static void t_the_module_opens_in_the_kit_with_the_shared_selectors(ctest_t *test) {
    CHECK(test, vlb_reset());
    CHECK(test, !evtest_kit_spoiled(vlb_kit()));
}

static void t_an_answer_for_another_subsystem_kind_has_no_handler(ctest_t *test) {
    CHECK_EQ_U64(test, view_list_module.handlers[0].least, sizeof(invoices_answered_list));
    CHECK(test, view_list_module.handlers[0].entry == &invoices_answered_list_entry);
}

CTEST_SUITE("view_list_module",
            {"the_module_declares_its_handler_reads_and_scratch", t_the_module_declares_its_handler_reads_and_scratch},
            {"the_module_opens_in_the_kit_with_the_shared_selectors", t_the_module_opens_in_the_kit_with_the_shared_selectors},
            {"an_answer_for_another_subsystem_kind_has_no_handler", t_an_answer_for_another_subsystem_kind_has_no_handler})
