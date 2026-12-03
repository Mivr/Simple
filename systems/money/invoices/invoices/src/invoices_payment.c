#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

static bool invoices_reference_ok(const invoices_payment *payment) {
    bool needs = payment->paid_by == INVOICES_PAID_BY_REQUEST || payment->paid_by == INVOICES_PAID_BY_LEDGER;
    return needs ? payment->reference != 0u : payment->reference == 0u;
}

static bool invoices_note_ok(const invoices_payment *payment) {
    if (payment->paid_by != INVOICES_PAID_ELSEWHERE) return payment->note.len == 0u;
    return payment->note.len >= 1u && payment->note.len <= INVOICES_NOTE_MAX && invoices_text_ok(payment->note);
}

static bool invoices_payment_fields_ok(const invoices_payment *payment, int64_t seconds) {
    if (payment->paid_by > INVOICES_PAID_ELSEWHERE || payment->person == 0u || seconds <= 0) return false;
    return invoices_reference_ok(payment) && invoices_note_ok(payment);
}

static bool invoices_target_known(const invoices_sources *reads, const invoices_payment *payment) {
    if (payment->paid_by == INVOICES_PAID_BY_LEDGER) return money_ledger_shared_entry(reads->ledger, payment->reference) != NULL;
    if (payment->paid_by != INVOICES_PAID_BY_REQUEST) return true;
    return invoices_request_status(reads->bank, payment->reference) != MONEY_INVOICES_REQUEST_UNKNOWN;
}

static bool invoices_target_usable(const invoices_sources *reads, const invoices_payment *payment) {
    const money_ledger_shared_record *entry;
    if (payment->paid_by == INVOICES_PAID_BY_REQUEST) {
        return invoices_request_status(reads->bank, payment->reference) != MONEY_INVOICES_REQUEST_CANCELLED;
    }
    if (payment->paid_by != INVOICES_PAID_BY_LEDGER) return true;
    entry = money_ledger_shared_entry(reads->ledger, payment->reference);
    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0 && entry->direction == LEDGER_SHARED_OUT;
}

static uint8_t invoices_unlink_problem(const invoices_sources *reads, const money_invoices_record *record) {
    if (record->paid_by == INVOICES_PAID_BY_NONE) return INVOICES_REJECT_NOT_LINKED;
    if (invoices_request_active(reads, record)) return INVOICES_REJECT_REQUEST_ACTIVE;
    return INVOICES_VALID;
}

static uint8_t invoices_link_problem(const invoices_sources *reads, const money_invoices_record *record,
                                     const invoices_payment *payment) {
    money_invoices_link link = invoices_link_of(reads, payment->invoice);
    uint32_t need = invoices_need(reads->invoices, payment->invoice, INVOICES_FIELD_PERSON_NOTE, payment->note.len);
    if (payment->paid_by != INVOICES_PAID_ELSEWHERE && record->paid_by == payment->paid_by &&
        record->paid_ref == payment->reference) {
        return INVOICES_UNCHANGED;
    }
    if (money_invoices_state_of(reads->invoices, payment->invoice) != INVOICES_READ ||
        record->kind == INVOICES_KIND_CREDIT_NOTE) {
        return INVOICES_REJECT_NOT_PAYABLE;
    }
    if (!invoices_target_usable(reads, payment)) return INVOICES_REJECT_UNUSABLE;
    if (money_invoices_link_live(reads->invoices, payment->invoice, &link)) return INVOICES_REJECT_ALREADY_LINKED;
    if (invoices_text_free(reads->invoices) < need) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

uint8_t invoices_payment_problem(const invoices_sources *reads, const invoices_payment *payment, int64_t seconds) {
    const money_invoices_record *record;
    if (!invoices_payment_fields_ok(payment, seconds)) return INVOICES_REJECT_BAD_FIELD;
    record = money_invoices_record_of(reads->invoices, payment->invoice);
    if (record == NULL || !invoices_target_known(reads, payment)) return INVOICES_REJECT_UNKNOWN;
    if (payment->paid_by == INVOICES_PAID_BY_NONE) return invoices_unlink_problem(reads, record);
    return invoices_link_problem(reads, record, payment);
}

bool invoices_emit_payment(ev_out *out, const invoices_payment *payment) {
    invoices_payment_set made = {.invoice = payment->invoice, .reference = payment->reference, .person = payment->person,
                                 .note_len = (uint16_t)payment->note.len, .paid_by = payment->paid_by};
    invoices_texts note = {.part = {payment->note}, .count = 1};
    return invoices_commit_tail(out, invoices_emit_payment_set(out, &made, payment->note.len), &note);
}
