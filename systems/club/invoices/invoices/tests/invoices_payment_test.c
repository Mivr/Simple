#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static void reset_with_invoice(void) {
    memset(&g_world, 0, sizeof g_world);
    (void)invfx_invoice(&g_world, 1, invfx_today() - 10, invfx_today() + 4);
}

static invoices_payment_t elsewhere(uint32_t invoice) {
    invoices_payment_t payment = invfx_payment(invoice, INVOICES_PAID_ELSEWHERE, 0);
    payment.note_len = 13;
    return payment;
}

static uint32_t cash_out(void) {
    return invfx_cash(&g_world, invfx_today() - 9, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
}

static unsigned set(const invoices_payment_t *payment) {
    return invfx_run(&g_world, INVOICES_SET_PAYMENT, payment, sizeof *payment, g_out);
}

static bool linked(const invoices_payment_t *payment) {
    return invfx_answered(set(payment), g_out, INVOICES_PAYMENT_SET);
}

static bool refused(const invoices_payment_t *payment, uint8_t reason) {
    return invfx_refused(set(payment), g_out, reason);
}

static uint8_t pay_state(void) {
    invoices_requests_t requests = invfx_requests(&g_world);
    return invoices_pay_state(&g_world.slice, &g_world.ledger, &requests, 1);
}

static void t_each_kind_of_link_is_stored(ctest_t *test) {
    invoices_payment_t payment;
    reset_with_invoice();
    payment = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, linked(&payment));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_by, INVOICES_PAID_BY_REQUEST);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_ref, 1);
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_REQUESTED);
    reset_with_invoice();
    payment = invfx_payment(1, INVOICES_PAID_BY_LEDGER, cash_out());
    CHECK(test, linked(&payment));
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_PAID);
    reset_with_invoice();
    payment = elsewhere(1);
    CHECK(test, linked(&payment));
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_PAID);
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_PERSON_NOTE, "owner's card."));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_PERSON_NOTE), "owner's card."));
}

static void t_the_same_link_again_changes_nothing(ctest_t *test) {
    invoices_payment_t request, cash;
    reset_with_invoice();
    request = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, linked(&request));
    CHECK_EQ_U64(test, set(&request), 0);
    invfx_set_request(&g_world, 1, PAYREQ_CANCELLED);
    CHECK_EQ_U64(test, set(&request), 0);
    cash = invfx_payment(1, INVOICES_PAID_BY_LEDGER, cash_out());
    CHECK(test, linked(&cash));
    CHECK_EQ_U64(test, set(&cash), 0);
}

static void t_payment_refusals_for_bad_fields(ctest_t *test) {
    invoices_payment_t payment;
    reset_with_invoice();
    payment = elsewhere(1), payment.paid_by = 4;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = elsewhere(1), payment.person = 0;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = elsewhere(1), payment.decided_utc = 0;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = elsewhere(1), payment.reserved[1] = 1;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = invfx_payment(1, INVOICES_PAID_BY_REQUEST, 0);
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = invfx_payment(1, INVOICES_PAID_BY_LEDGER, 0);
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = invfx_payment(1, INVOICES_PAID_BY_NONE, 3);
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = elsewhere(1), payment.reference = 3;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).reference, 3);
    payment = elsewhere(1), payment.note_len = 0;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = elsewhere(1), payment.note_len = 161;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
    payment = invfx_payment(1, INVOICES_PAID_BY_NONE, 0), payment.note_len = 2;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
}

static void t_unknown_invoices_entries_and_requests(ctest_t *test) {
    invoices_payment_t payment;
    reset_with_invoice();
    payment = elsewhere(2);
    CHECK(test, refused(&payment, INVOICES_REJECT_UNKNOWN));
    payment = invfx_payment(1, INVOICES_PAID_BY_LEDGER, 1);
    CHECK(test, refused(&payment, INVOICES_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).reference, 1);
    payment = invfx_payment(1, INVOICES_PAID_BY_REQUEST, 1);
    CHECK(test, refused(&payment, INVOICES_REJECT_UNKNOWN));
    payment = elsewhere(2), payment.person = 0;
    CHECK(test, refused(&payment, INVOICES_REJECT_BAD_FIELD));
}

static void t_only_a_read_invoice_that_is_not_a_credit_note_is_payable(ctest_t *test) {
    invoices_reading_t reading;
    invoices_reading_t correction = invfx_correction(1, (uint16_t)(1u << (INVOICES_FIELD_KIND - 1u)));
    invoices_mark_t verdict = invfx_mark(1, 3);
    invoices_payment_t payment = elsewhere(2);
    static const uint8_t outcomes[] = {INVOICES_UNREADABLE, INVOICES_SKIPPED, INVOICES_NOT_INVOICE};
    size_t position;
    reset_with_invoice();
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    CHECK(test, refused(&payment, INVOICES_REJECT_NOT_PAYABLE));
    for (position = 0; position < sizeof outcomes; position++) {
        memset(&reading, 0, sizeof reading);
        reading.invoice = 2, reading.outcome = outcomes[position], reading.note_len = 3;
        CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_PUT_READING, &reading, sizeof reading, g_out),
                                   g_out, INVOICES_READING_SET));
        CHECK(test, refused(&payment, INVOICES_REJECT_NOT_PAYABLE));
    }
    correction.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_CORRECT, &correction, sizeof correction, g_out), g_out,
                               INVOICES_CORRECTED));
    payment = elsewhere(1);
    CHECK(test, refused(&payment, INVOICES_REJECT_NOT_PAYABLE));
    correction.kind = INVOICES_KIND_PROFORMA;
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_CORRECT, &correction, sizeof correction, g_out), g_out,
                               INVOICES_CORRECTED));
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_MARK, &verdict, sizeof verdict, g_out), g_out,
                               INVOICES_MARKED));
    CHECK(test, refused(&payment, INVOICES_REJECT_NOT_PAYABLE));
}

static void t_unusable_entries_and_requests(ctest_t *test) {
    invoices_payment_t payment;
    uint32_t voided, takings;
    reset_with_invoice();
    voided = cash_out();
    invfx_void_cash(&g_world, voided);
    payment = invfx_payment(1, INVOICES_PAID_BY_LEDGER, voided);
    CHECK(test, refused(&payment, INVOICES_REJECT_UNUSABLE));
    takings = invfx_cash(&g_world, invfx_today() - 9, INVFX_GROSS, LEDGER_IN, LEDGER_KIND_INCOME);
    payment = invfx_payment(1, INVOICES_PAID_BY_LEDGER, takings);
    CHECK(test, refused(&payment, INVOICES_REJECT_UNUSABLE));
    payment = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_CANCELLED));
    CHECK(test, refused(&payment, INVOICES_REJECT_UNUSABLE));
}

static void t_each_live_link_refuses_another(ctest_t *test) {
    invoices_payment_t request, cash, other;
    reset_with_invoice();
    request = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    cash = invfx_payment(1, INVOICES_PAID_BY_LEDGER, cash_out());
    other = elsewhere(1);
    CHECK(test, linked(&request));
    CHECK(test, refused(&cash, INVOICES_REJECT_ALREADY_LINKED));
    invfx_set_request(&g_world, 1, PAYREQ_PAID);
    CHECK(test, refused(&other, INVOICES_REJECT_ALREADY_LINKED));
    reset_with_invoice();
    cash = invfx_payment(1, INVOICES_PAID_BY_LEDGER, cash_out());
    request = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, linked(&cash));
    CHECK(test, refused(&request, INVOICES_REJECT_ALREADY_LINKED));
    reset_with_invoice();
    other = elsewhere(1);
    CHECK(test, linked(&other));
    CHECK(test, refused(&other, INVOICES_REJECT_ALREADY_LINKED));
}

static void t_a_dead_link_is_replaced(ctest_t *test) {
    invoices_payment_t first, second, cash;
    reset_with_invoice();
    first = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, linked(&first));
    invfx_set_request(&g_world, 1, PAYREQ_CANCELLED);
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_UNPAID);
    second = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, linked(&second));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_ref, 2);
    invfx_set_request(&g_world, 2, PAYREQ_CANCELLED);
    cash = invfx_payment(1, INVOICES_PAID_BY_LEDGER, cash_out());
    CHECK(test, linked(&cash));
    invfx_void_cash(&g_world, cash.reference);
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_UNPAID);
    first = elsewhere(1);
    CHECK(test, linked(&first));
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_PAID);
}

static void t_an_unlink_needs_a_link_that_is_not_an_active_request(ctest_t *test) {
    invoices_payment_t unlink = invfx_payment(1, INVOICES_PAID_BY_NONE, 0), request;
    reset_with_invoice();
    CHECK(test, refused(&unlink, INVOICES_REJECT_NOT_LINKED));
    request = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, linked(&request));
    CHECK(test, refused(&unlink, INVOICES_REJECT_REQUEST_ACTIVE));
    invfx_set_request(&g_world, 1, PAYREQ_PAID);
    CHECK(test, refused(&unlink, INVOICES_REJECT_REQUEST_ACTIVE));
    invfx_set_request(&g_world, 1, PAYREQ_CANCELLED);
    CHECK(test, linked(&unlink));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_by, INVOICES_PAID_BY_NONE);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_ref, 0);
    CHECK(test, refused(&unlink, INVOICES_REJECT_NOT_LINKED));
    request = elsewhere(1);
    CHECK(test, linked(&request));
    CHECK(test, linked(&unlink));
    CHECK_EQ_U64(test, pay_state(), INVOICES_PAY_UNPAID);
}

CTEST_SUITE("invoices_payment",
    {"each_kind_of_link_is_stored", t_each_kind_of_link_is_stored},
    {"the_same_link_again_changes_nothing", t_the_same_link_again_changes_nothing},
    {"payment_refusals_for_bad_fields", t_payment_refusals_for_bad_fields},
    {"unknown_invoices_entries_and_requests", t_unknown_invoices_entries_and_requests},
    {"only_a_read_invoice_that_is_not_a_credit_note_is_payable",
     t_only_a_read_invoice_that_is_not_a_credit_note_is_payable},
    {"unusable_entries_and_requests", t_unusable_entries_and_requests},
    {"each_live_link_refuses_another", t_each_live_link_refuses_another},
    {"a_dead_link_is_replaced", t_a_dead_link_is_replaced},
    {"an_unlink_needs_a_link_that_is_not_an_active_request", t_an_unlink_needs_a_link_that_is_not_an_active_request})
