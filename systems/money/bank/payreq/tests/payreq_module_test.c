#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/payreq/tests/payreq_direct.h"

static const ev_handler *row_of(const ev_module *module, uint16_t kind) {
    for (uint16_t row = 0; row < module->handler_count; row++) {
        if (module->handlers[row].kind == kind) return &module->handlers[row];
    }
    return NULL;
}

static bool emits_kind(const ev_handler *row, uint16_t kind) {
    for (uint16_t index = 0; row != NULL && index < row->emit_count; index++) {
        if (row->emits[index].kind == kind) return true;
    }
    return false;
}

static void t_the_module_wires_into_money_beside_its_shared_books(ctest_t *test) {
    evwire_report report;
    memset(&report, 0, sizeof report);
    CHECK_EQ_U64(test, direct_open(&report), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
    CHECK(test, payreq_direct_instance() != NULL);
}

static void t_the_raise_slots_name_fronts_notify_kinds(ctest_t *test) {
    evwire_report report;
    const evplan_instance *instance;
    CHECK_EQ_U64(test, direct_open(&report), EVPLAN_OK);
    instance = payreq_direct_instance();
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.slot_count, 8);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 0), MONEY_FOREIGN_NOTIFY_RAISE);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 1), MONEY_FOREIGN_NOTIFY_OPENED);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 2), MONEY_FOREIGN_NOTIFY_REJECTED);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, PAYREQ_BIND_RECEIPT_SET), MONEY_SALES_RECEIPT_SET);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, PAYREQ_BIND_SALES_REJECTED), MONEY_SALES_REJECTED);
}

static void t_the_reads_are_its_raises_and_the_four_books(ctest_t *test) {
    evwire_report report;
    const evplan_instance *instance;
    CHECK_EQ_U64(test, direct_open(&report), EVPLAN_OK);
    instance = payreq_direct_instance();
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.read_count, 5);
    CHECK(test, ev_view_state(&instance->view, 0, sizeof(payreq_raises)) == &direct_payreq()->raises);
    CHECK(test, ev_view_state(&instance->view, 1, sizeof(money_bank_bank)) == payreq_direct_bank());
    CHECK(test, ev_view_state(&instance->view, 2, sizeof(money_invoices_slice)) == payreq_direct_invoices());
    CHECK(test, ev_view_state(&instance->view, 3, sizeof(money_ledger_shared_ledger)) == direct_ledger());
    CHECK(test, ev_view_state(&instance->view, 4, sizeof(money_sales_shared_sales)) == payreq_direct_sales());
}

static void t_the_request_handler_may_send_set_payment_to_invoices(ctest_t *test) {
    const ev_handler *row = row_of(&payreq_module, BANK_PAYREQ_REQUEST);
    CHECK(test, emits_kind(row, INVOICES_SET_PAYMENT));
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_SET_PAYMENT) == &invoices_set_payment_entry);
    CHECK(test, emits_kind(row, BANK_PAYREQ_ADDED) && emits_kind(row, BANK_ANSWERED_REQUESTS));
}

static void t_the_bench_variant_drops_only_set_payment(ctest_t *test) {
    const ev_handler *real = row_of(&payreq_module, BANK_PAYREQ_REQUEST);
    const ev_handler *variant;
    CHECK(test, payreq_bench_open());
    variant = row_of(bench_variant(), BANK_PAYREQ_REQUEST);
    CHECK(test, real != NULL && variant != NULL);
    if (real == NULL || variant == NULL) return;
    CHECK_EQ_U64(test, variant->emit_count + 1u, real->emit_count);
    CHECK(test, !emits_kind(variant, INVOICES_SET_PAYMENT));
    CHECK(test, emits_kind(variant, BANK_PAYREQ_ADDED) && emits_kind(variant, BANK_PAYREQ_REJECTED));
}

static void t_the_tick_raises_through_the_notify_slot_and_wakes(ctest_t *test) {
    const ev_handler *tick = row_of(&payreq_module, BANK_CLOCK_TICK);
    const ev_handler *refused = row_of(&payreq_module, EV_KIND_STEP_REFUSED);
    CHECK(test, emits_kind(tick, EV_SCOPE_SLOT * EV_SCOPE_KINDS));
    CHECK(test, emits_kind(tick, BANK_CLOCK_WAKE));
    CHECK_EQ_U64(test, tick == NULL ? 0u : tick->emit_count, 2);
    CHECK(test, emits_kind(refused, BANK_RAISE_REFUSED));
    CHECK(test, emits_kind(refused, BANK_CLOCK_WAKE));
    CHECK_EQ_U64(test, refused == NULL ? 0u : refused->emit_count, 2);
}

static void t_the_wake_handlers_only_wake(ctest_t *test) {
    CHECK_EQ_U64(test, payreq_module.handler_count, 17);
    for (uint16_t row = 5; row < payreq_module.handler_count; row++) {
        const ev_handler *handler = &payreq_module.handlers[row];
        CHECK_EQ_U64(test, handler->emit_count, 1);
        CHECK_EQ_U64(test, handler->emits[0].kind, BANK_CLOCK_WAKE);
    }
}

static void t_the_state_is_the_raises_then_the_reasons(ctest_t *test) {
    CHECK_EQ_U64(test, payreq_module.state_bytes, PAYREQ_STATE_BYTES);
    CHECK_EQ_U64(test, payreq_module.selector_count, 2);
    CHECK_EQ_STR(test, payreq_module.selectors[0].name, "bank.payreq_raises");
    CHECK_EQ_STR(test, payreq_module.selectors[1].name, "bank.payreq_reasons");
    CHECK_EQ_U64(test, payreq_module.selectors[1].offset, PAYREQ_RAISES_BYTES);
}

CTEST_SUITE("payreq_module",
            {"the_module_wires_into_money_beside_its_shared_books", t_the_module_wires_into_money_beside_its_shared_books},
            {"the_raise_slots_name_fronts_notify_kinds", t_the_raise_slots_name_fronts_notify_kinds},
            {"the_reads_are_its_raises_and_the_four_books", t_the_reads_are_its_raises_and_the_four_books},
            {"the_request_handler_may_send_set_payment_to_invoices",
             t_the_request_handler_may_send_set_payment_to_invoices},
            {"the_bench_variant_drops_only_set_payment", t_the_bench_variant_drops_only_set_payment},
            {"the_tick_raises_through_the_notify_slot_and_wakes", t_the_tick_raises_through_the_notify_slot_and_wakes},
            {"the_wake_handlers_only_wake", t_the_wake_handlers_only_wake},
            {"the_state_is_the_raises_then_the_reasons", t_the_state_is_the_raises_then_the_reasons})
