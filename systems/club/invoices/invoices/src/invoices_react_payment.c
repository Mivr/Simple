#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static bool reference_ok(const invoices_payment_t *payment) {
    bool needs_reference =
        payment->paid_by == INVOICES_PAID_BY_REQUEST || payment->paid_by == INVOICES_PAID_BY_LEDGER;
    return needs_reference ? payment->reference != 0 : payment->reference == 0;
}

static bool note_ok(const invoices_payment_t *payment) {
    if (payment->paid_by != INVOICES_PAID_ELSEWHERE) return payment->note_len == 0;
    return payment->note_len >= 1 && payment->note_len <= INVOICES_NOTE_MAX;
}

static bool payment_fields_ok(const invoices_payment_t *payment) {
    if (payment->paid_by > INVOICES_PAID_ELSEWHERE || payment->person == 0 || payment->decided_utc <= 0) return false;
    if (!invoices_zero(payment->reserved, sizeof payment->reserved)) return false;
    return reference_ok(payment) && note_ok(payment);
}

static bool target_known(const invoices_view_t *view, const invoices_payment_t *payment) {
    if (payment->paid_by == INVOICES_PAID_BY_LEDGER) return ledger_entry(view->ledger, payment->reference) != NULL;
    if (payment->paid_by != INVOICES_PAID_BY_REQUEST) return true;
    return invoices_request_status(&view->requests, payment->reference) != INVOICES_REQUEST_UNKNOWN;
}

static uint8_t unlink_problem(const invoices_view_t *view, const invoices_record_t *record) {
    if (record->paid_by == INVOICES_PAID_BY_NONE) return INVOICES_REJECT_NOT_LINKED;
    if (invoices_request_active(record, &view->requests)) return INVOICES_REJECT_REQUEST_ACTIVE;
    return INVOICES_VALID;
}

static bool target_usable(const invoices_view_t *view, const invoices_payment_t *payment) {
    if (payment->paid_by == INVOICES_PAID_BY_LEDGER) {
        const ledger_record_t *entry = ledger_entry(view->ledger, payment->reference);
        return entry != NULL && (entry->flags & LEDGER_FLAG_VOIDED) == 0 && entry->direction == LEDGER_OUT;
    }
    if (payment->paid_by != INVOICES_PAID_BY_REQUEST) return true;
    return invoices_request_status(&view->requests, payment->reference) != INVOICES_REQUEST_CANCELLED;
}

static uint8_t link_problem(const invoices_view_t *view, const invoices_record_t *record,
                            const invoices_payment_t *payment) {
    uint32_t invoice = payment->invoice;
    if (payment->paid_by != INVOICES_PAID_ELSEWHERE && record->paid_by == payment->paid_by &&
        record->paid_ref == payment->reference) {
        return INVOICES_NOTHING;
    }
    if (invoices_state(view->slice, invoice) != INVOICES_READ || record->kind == INVOICES_KIND_CREDIT_NOTE) {
        return INVOICES_REJECT_NOT_PAYABLE;
    }
    if (!target_usable(view, payment)) return INVOICES_REJECT_UNUSABLE;
    if (invoices_link_live(record, view->ledger, &view->requests)) return INVOICES_REJECT_ALREADY_LINKED;
    if (invoices_pool_free(view->texts) < payment->note_len) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

static uint8_t payment_problem(const invoices_view_t *view, const invoices_payment_t *payment) {
    const invoices_record_t *record;
    if (!payment_fields_ok(payment)) return INVOICES_REJECT_BAD_FIELD;
    record = invoices_record(view->slice, payment->invoice);
    if (record == NULL || !target_known(view, payment)) return INVOICES_REJECT_UNKNOWN;
    if (payment->paid_by == INVOICES_PAID_BY_NONE) return unlink_problem(view, record);
    return link_problem(view, record, payment);
}

void invoices_react_payment(const invoices_view_t *view, const ev_t *command, rx_emit_t *out) {
    invoices_payment_t payment;
    invoices_rejected_t rejected;
    uint8_t problem;
    if (!ev_get(command, invoices_row(INVOICES_SET_PAYMENT), &payment, sizeof payment)) return;
    problem = payment_problem(view, &payment);
    if (problem == INVOICES_NOTHING) return;
    if (problem == INVOICES_VALID) {
        invoices_emit(out, command, INVOICES_PAYMENT_SET, &payment, sizeof payment);
        return;
    }
    memset(&rejected, 0, sizeof rejected);
    rejected.invoice = payment.invoice;
    rejected.reference = payment.reference;
    rejected.reason = problem;
    invoices_refuse(out, command, &rejected);
}
