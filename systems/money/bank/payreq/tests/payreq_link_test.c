#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_direct.h"

enum { FIRST = 101, SECOND = 102, THIRD = 103, LEDGER_ENTRY = 40 };

static bank_payreq_request request_of(uint32_t first, uint32_t second) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today() + 1, bench_iban_bg);
    request.invoice_count = 2;
    request.invoices[0] = first;
    request.invoices[1] = second;
    return request;
}

static bool direct_ready(void) {
    evwire_report report;
    return direct_open(&report) == EVPLAN_OK;
}

static uint8_t predicted(uint32_t invoice) {
    bank_payreq_request request = request_of(invoice, 0);
    bank_answered_requests answered;
    request.invoice_count = 1;
    if (!direct_ask(&request, payreq_bench_reason) || !payreq_direct_sound() || !direct_answered(&answered)) return 0xFF;
    return answered.outcome == BANK_OUTCOME_DONE ? answered.link_reasons[0] : 0xFE;
}

static bool payment_is(uint32_t nth, uint32_t invoice, uint32_t request) {
    invoices_set_payment payment;
    ev_head head;
    const unsigned char *payload = NULL;
    if (!payreq_direct_output(INVOICES_SET_PAYMENT, nth, &head, &payload) || head.len != sizeof payment) return false;
    memcpy(&payment, payload, sizeof payment);
    if (payment.invoice != invoice || payment.reference != request || payment.person != BENCH_PERSON) return false;
    return payment.paid_by == INVOICES_PAID_BY_REQUEST && payment.note_len == 0;
}

static void t_invoices_named_in_a_request_are_set_to_it(ctest_t *test) {
    bank_payreq_request request = request_of(FIRST, SECOND);
    bank_answered_requests answered;
    CHECK(test, direct_ready());
    bench_put_invoice(payreq_direct_invoices(), FIRST, INVOICES_KIND_INVOICE);
    bench_put_invoice(payreq_direct_invoices(), SECOND, INVOICES_KIND_DEBIT_NOTE);
    CHECK(test, direct_ask(&request, payreq_bench_reason));
    CHECK(test, payreq_direct_sound());
    CHECK_EQ_U64(test, payreq_direct_count(BANK_PAYREQ_ADDED), 1);
    CHECK_EQ_U64(test, payreq_direct_count(INVOICES_SET_PAYMENT), 2);
    CHECK(test, payment_is(0, FIRST, 1) && payment_is(1, SECOND, 1));
    CHECK(test, direct_answered(&answered));
    CHECK_EQ_U64(test, answered.invoice_count, 2);
    CHECK_EQ_U64(test, answered.invoices[1], SECOND);
    CHECK_EQ_U64(test, answered.link_reasons[0], 0);
    CHECK_EQ_U64(test, answered.link_reasons[1], 0);
}

static void t_the_link_goes_to_the_new_request_number(ctest_t *test) {
    bank_payreq_request request = request_of(FIRST, 0);
    request.invoice_count = 1;
    CHECK(test, direct_ready());
    bench_put_invoice(payreq_direct_invoices(), FIRST, INVOICES_KIND_INVOICE);
    bench_put_request(payreq_direct_bank(), 1, MONEY_BANK_CANCELLED);
    bench_put_request(payreq_direct_bank(), 2, MONEY_BANK_PAID);
    CHECK(test, direct_ask(&request, payreq_bench_reason));
    CHECK(test, payment_is(0, FIRST, 3));
}

static void t_an_unknown_invoice_is_predicted_unknown(ctest_t *test) {
    CHECK(test, direct_ready());
    bench_put_invoice(payreq_direct_invoices(), FIRST, INVOICES_KIND_INVOICE);
    CHECK_EQ_U64(test, predicted(SECOND), INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, payreq_direct_count(INVOICES_SET_PAYMENT), 1);
    CHECK(test, payment_is(0, SECOND, 1));
}

static void t_an_invoice_id_outside_the_book_is_not_sent(ctest_t *test) {
    CHECK(test, direct_ready());
    CHECK_EQ_U64(test, predicted(0), INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, payreq_direct_count(INVOICES_SET_PAYMENT), 0);
    CHECK_EQ_U64(test, predicted(INVOICES_ID_MAX + 1u), INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, payreq_direct_count(INVOICES_SET_PAYMENT), 0);
    CHECK_EQ_U64(test, predicted(UINT32_MAX), INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, payreq_direct_count(INVOICES_SET_PAYMENT), 0);
    CHECK_EQ_U64(test, payreq_direct_count(BANK_PAYREQ_ADDED), 1);
}

static void t_an_unread_invoice_or_credit_note_is_not_payable(ctest_t *test) {
    CHECK(test, direct_ready());
    bench_put_unread(payreq_direct_invoices(), FIRST);
    bench_put_invoice(payreq_direct_invoices(), SECOND, INVOICES_KIND_CREDIT_NOTE);
    bench_put_invoice(payreq_direct_invoices(), THIRD, INVOICES_KIND_PROFORMA);
    CHECK_EQ_U64(test, predicted(FIRST), INVOICES_REJECT_NOT_PAYABLE);
    CHECK_EQ_U64(test, predicted(SECOND), INVOICES_REJECT_NOT_PAYABLE);
    CHECK_EQ_U64(test, predicted(THIRD), 0);
}

static void t_an_invoice_of_an_open_or_paid_request_is_already_linked(ctest_t *test) {
    CHECK(test, direct_ready());
    bench_put_request(payreq_direct_bank(), 1, MONEY_BANK_REQUESTED);
    bench_put_request(payreq_direct_bank(), 2, MONEY_BANK_PAID);
    bench_put_request(payreq_direct_bank(), 3, MONEY_BANK_CANCELLED);
    bench_put_invoice(payreq_direct_invoices(), FIRST, INVOICES_KIND_INVOICE);
    bench_put_invoice(payreq_direct_invoices(), SECOND, INVOICES_KIND_INVOICE);
    bench_put_invoice(payreq_direct_invoices(), THIRD, INVOICES_KIND_INVOICE);
    bench_link_invoice(payreq_direct_invoices(), FIRST, INVOICES_PAID_BY_REQUEST, 1);
    bench_link_invoice(payreq_direct_invoices(), SECOND, INVOICES_PAID_BY_REQUEST, 2);
    bench_link_invoice(payreq_direct_invoices(), THIRD, INVOICES_PAID_BY_REQUEST, 3);
    CHECK_EQ_U64(test, predicted(FIRST), INVOICES_REJECT_ALREADY_LINKED);
    CHECK_EQ_U64(test, predicted(SECOND), INVOICES_REJECT_ALREADY_LINKED);
    CHECK_EQ_U64(test, predicted(THIRD), 0);
}

static void t_an_invoice_paid_by_a_live_ledger_entry_is_already_linked(ctest_t *test) {
    CHECK(test, direct_ready());
    payreq_bench_put_entry(direct_ledger(), LEDGER_ENTRY, false);
    payreq_bench_put_entry(direct_ledger(), LEDGER_ENTRY + 1u, true);
    bench_put_invoice(payreq_direct_invoices(), FIRST, INVOICES_KIND_INVOICE);
    bench_put_invoice(payreq_direct_invoices(), SECOND, INVOICES_KIND_INVOICE);
    bench_put_invoice(payreq_direct_invoices(), THIRD, INVOICES_KIND_INVOICE);
    bench_link_invoice(payreq_direct_invoices(), FIRST, INVOICES_PAID_BY_LEDGER, LEDGER_ENTRY);
    bench_link_invoice(payreq_direct_invoices(), SECOND, INVOICES_PAID_BY_LEDGER, LEDGER_ENTRY + 1u);
    bench_link_invoice(payreq_direct_invoices(), THIRD, INVOICES_PAID_BY_LEDGER, LEDGER_ENTRY + 2u);
    CHECK_EQ_U64(test, predicted(FIRST), INVOICES_REJECT_ALREADY_LINKED);
    CHECK_EQ_U64(test, predicted(SECOND), 0);
    CHECK_EQ_U64(test, predicted(THIRD), 0);
}

static void t_an_invoice_paid_elsewhere_is_already_linked(ctest_t *test) {
    CHECK(test, direct_ready());
    bench_put_invoice(payreq_direct_invoices(), FIRST, INVOICES_KIND_INVOICE);
    bench_link_invoice(payreq_direct_invoices(), FIRST, INVOICES_PAID_ELSEWHERE, 0);
    CHECK_EQ_U64(test, predicted(FIRST), INVOICES_REJECT_ALREADY_LINKED);
    CHECK_EQ_U64(test, payreq_direct_count(INVOICES_SET_PAYMENT), 1);
}

static void t_an_invoice_already_set_to_the_new_request_is_linked(ctest_t *test) {
    CHECK(test, direct_ready());
    bench_put_unread(payreq_direct_invoices(), FIRST);
    bench_link_invoice(payreq_direct_invoices(), FIRST, INVOICES_PAID_BY_REQUEST, 1);
    CHECK_EQ_U64(test, predicted(FIRST), 0);
}

static void t_the_kit_adds_a_request_whose_invoice_ids_are_outside_the_book(ctest_t *test) {
    bank_payreq_request request = request_of(0, INVOICES_ID_MAX + 1u);
    bank_answered_requests answered;
    CHECK(test, payreq_bench_open());
    bench_put_invoice(payreq_bench_invoices(), FIRST, INVOICES_KIND_INVOICE);
    CHECK_EQ_I64(test, payreq_bench_preset_invoices(), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(1));
    CHECK(test, payreq_bench_answered(&answered));
    CHECK_EQ_U64(test, answered.link_reasons[0], INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, answered.link_reasons[1], INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), 1);
}

CTEST_SUITE("payreq_link",
            {"invoices_named_in_a_request_are_set_to_it", t_invoices_named_in_a_request_are_set_to_it},
            {"the_link_goes_to_the_new_request_number", t_the_link_goes_to_the_new_request_number},
            {"an_unknown_invoice_is_predicted_unknown", t_an_unknown_invoice_is_predicted_unknown},
            {"an_invoice_id_outside_the_book_is_not_sent", t_an_invoice_id_outside_the_book_is_not_sent},
            {"an_unread_invoice_or_credit_note_is_not_payable", t_an_unread_invoice_or_credit_note_is_not_payable},
            {"an_invoice_of_an_open_or_paid_request_is_already_linked",
             t_an_invoice_of_an_open_or_paid_request_is_already_linked},
            {"an_invoice_paid_by_a_live_ledger_entry_is_already_linked",
             t_an_invoice_paid_by_a_live_ledger_entry_is_already_linked},
            {"an_invoice_paid_elsewhere_is_already_linked", t_an_invoice_paid_elsewhere_is_already_linked},
            {"an_invoice_already_set_to_the_new_request_is_linked",
             t_an_invoice_already_set_to_the_new_request_is_linked},
            {"the_kit_adds_a_request_whose_invoice_ids_are_outside_the_book",
             t_the_kit_adds_a_request_whose_invoice_ids_are_outside_the_book})
