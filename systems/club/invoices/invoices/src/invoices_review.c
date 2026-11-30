#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static const invoices_record_t *read_record(const invoices_slice_t *slice, uint32_t invoice) {
    return invoices_state(slice, invoice) == INVOICES_READ ? invoices_record(slice, invoice) : NULL;
}

uint32_t invoices_twin(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    const invoices_record_t *record = read_record(slice, invoice);
    core_str_t number = invoices_text(texts, invoice, INVOICES_FIELD_NUMBER);
    uint32_t other;
    if (record == NULL || record->eik[0] == 0 || number.len == 0) return 0;
    for (other = 1; other <= invoices_used(slice); other++) {
        if (other == invoice || memcmp(slice->records[other - 1u].eik, record->eik, sizeof record->eik) != 0) {
            continue;
        }
        if (invoices_state(slice, other) != INVOICES_READ) continue;
        if (core_str_eq(invoices_text(texts, other, INVOICES_FIELD_NUMBER), number)) return other;
    }
    return 0;
}

static uint16_t missing_if(bool missing, uint8_t field) {
    return missing ? invoices_bit(field) : 0;
}

static uint16_t missing_fields(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    const invoices_record_t *record = &slice->records[invoice - 1u];
    bool no_iban = invoices_stored_code(slice, record, INVOICES_FIELD_IBAN).len == 0;
    uint16_t missing = 0;
    missing |= missing_if(invoices_text(texts, invoice, INVOICES_FIELD_SUPPLIER).len == 0, INVOICES_FIELD_SUPPLIER);
    missing |= missing_if(record->eik[0] == 0, INVOICES_FIELD_EIK);
    missing |= missing_if(invoices_text(texts, invoice, INVOICES_FIELD_NUMBER).len == 0, INVOICES_FIELD_NUMBER);
    missing |= missing_if(record->issued_day == 0, INVOICES_FIELD_ISSUED);
    missing |= missing_if(record->gross_cents == 0, INVOICES_FIELD_GROSS);
    missing |= missing_if(record->currency == 0, INVOICES_FIELD_CURRENCY);
    missing |= missing_if(record->method == INVOICES_METHOD_BANK && no_iban, INVOICES_FIELD_IBAN);
    return missing;
}

uint16_t invoices_check_fields(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    const invoices_record_t *record = read_record(slice, invoice);
    if (record == NULL || texts == NULL) return 0;
    return (uint16_t)(record->review | missing_fields(slice, texts, invoice));
}

static bool texts_incomplete(const invoices_texts_t *texts, uint32_t invoice) {
    size_t slot;
    for (slot = 0; slot < INVOICES_TEXT_REFS; slot++) {
        const invoices_text_ref_t *ref = &texts->refs[invoice - 1u][slot];
        if (ref->declared != 0 && !invoices_ref_complete(ref)) return true;
    }
    return false;
}

static bool totals_differ(const invoices_record_t *record) {
    int64_t difference;
    if (record->net_cents == 0 || record->vat_cents == 0 || record->gross_cents == 0) return false;
    difference = (int64_t)record->net_cents + record->vat_cents - record->gross_cents;
    return difference > INVOICES_TOTALS_TOLERANCE_CENTS || difference < -INVOICES_TOTALS_TOLERANCE_CENTS;
}

static uint32_t code_problems(const invoices_slice_t *slice, const invoices_record_t *record) {
    core_str_t eik = invoices_stored_code(slice, record, INVOICES_FIELD_EIK);
    core_str_t iban = invoices_stored_code(slice, record, INVOICES_FIELD_IBAN);
    uint32_t problems = 0;
    if (eik.len != 0 && !invoices_eik_valid(eik)) problems |= INVOICES_PROBLEM_EIK_CHECK;
    if (iban.len != 0 && !invoices_iban_valid(iban)) problems |= INVOICES_PROBLEM_IBAN_CHECK;
    return problems;
}

static uint32_t read_problems(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    const invoices_record_t *record = &slice->records[invoice - 1u];
    uint32_t problems = code_problems(slice, record);
    if (record->review != 0) problems |= INVOICES_PROBLEM_REVIEW;
    if (missing_fields(slice, texts, invoice) != 0) problems |= INVOICES_PROBLEM_MISSING;
    if (totals_differ(record)) problems |= INVOICES_PROBLEM_TOTALS;
    if (record->pending != 0 || texts_incomplete(texts, invoice)) problems |= INVOICES_PROBLEM_INCOMPLETE;
    if (invoices_twin(slice, texts, invoice) != 0) problems |= INVOICES_PROBLEM_TWIN;
    return problems;
}

uint32_t invoices_problems(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    uint8_t state = invoices_state(slice, invoice);
    if (texts == NULL) return 0;
    if (state == INVOICES_UNREADABLE) return INVOICES_PROBLEM_UNREADABLE;
    return state == INVOICES_READ ? read_problems(slice, texts, invoice) : 0;
}

bool invoices_notify_dates_hold(const invoices_slice_t *slice, uint32_t invoice, int32_t today) {
    const invoices_record_t *record = read_record(slice, invoice);
    int32_t due;
    if (record == NULL) return false;
    if (record->kind != INVOICES_KIND_INVOICE && record->kind != INVOICES_KIND_DEBIT_NOTE) return false;
    due = invoices_due_day(slice, invoice);
    if (due == 0 || today <= due) return false;
    return due >= invoices_found_day(slice, invoice) && today <= due + INVOICES_NOTIFY_WINDOW_DAYS;
}

bool invoices_should_notify(const invoices_slice_t *slice, const invoices_texts_t *texts, const ledger_slice_t *ledger,
                            const invoices_requests_t *requests, uint32_t invoice, int32_t today) {
    if (texts == NULL || !invoices_notify_dates_hold(slice, invoice, today)) return false;
    return invoices_pay_state(slice, ledger, requests, invoice) == INVOICES_PAY_UNPAID;
}
