#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/invoices/invoices/src/invoices_internal.h"

static core_str_t nothing(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

const invoices_record_t *invoices_record(const invoices_slice_t *slice, uint32_t invoice) {
    if (slice == NULL || invoice == 0 || invoice > invoices_used(slice)) return NULL;
    return &slice->records[invoice - 1u];
}

bool invoices_exists(const invoices_slice_t *slice, uint32_t invoice) {
    return invoices_record(slice, invoice) != NULL;
}

uint32_t invoices_by_checksum(const invoices_slice_t *slice, const uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    uint32_t invoice;
    if (slice == NULL || checksum == NULL) return 0;
    for (invoice = 1; invoice <= invoices_used(slice); invoice++) {
        if (memcmp(slice->records[invoice - 1u].checksum, checksum, INVOICES_CHECKSUM_BYTES) == 0) return invoice;
    }
    return 0;
}

uint8_t invoices_state(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    if (record == NULL) return 0;
    if (record->verdict == INVOICES_VERDICT_NOT_INVOICE) return INVOICES_NOT_INVOICE;
    if (record->verdict == INVOICES_VERDICT_INVOICE || record->corrected != 0) return INVOICES_READ;
    return record->reader_state;
}

static const invoices_record_t *read_record(const invoices_slice_t *slice, uint32_t invoice) {
    return invoices_state(slice, invoice) == INVOICES_READ ? invoices_record(slice, invoice) : NULL;
}

int64_t invoices_gross_cents(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = read_record(slice, invoice);
    int64_t euro = 0;
    if (record == NULL || !invoices_to_euro(record->gross_cents, record->currency, &euro)) return 0;
    if (record->kind == INVOICES_KIND_CREDIT_NOTE && euro > 0) return -euro;
    return euro;
}

core_str_t invoices_stored_code(const invoices_slice_t *slice, const invoices_record_t *record, uint8_t field) {
    core_str_t code = nothing();
    if (field == INVOICES_FIELD_EIK) {
        code.ptr = record->eik;
        code.len = invoices_bounded_len(record->eik, sizeof record->eik);
    } else if (field == INVOICES_FIELD_BIC) {
        code.ptr = record->bic;
        code.len = invoices_bounded_len(record->bic, sizeof record->bic);
    } else if (field == INVOICES_FIELD_IBAN && record->iban != 0 && record->iban <= slice->n_ibans &&
               record->iban <= INVOICES_IBANS_CAP) {
        code.ptr = slice->ibans[record->iban - 1u].iban;
        code.len = slice->ibans[record->iban - 1u].len;
    }
    return code.len == 0 ? nothing() : code;
}

core_str_t invoices_iban(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = read_record(slice, invoice);
    core_str_t iban;
    if (record == NULL) return nothing();
    iban = invoices_stored_code(slice, record, INVOICES_FIELD_IBAN);
    return invoices_iban_valid(iban) ? iban : nothing();
}

core_str_t invoices_code(const invoices_slice_t *slice, uint32_t invoice, uint8_t field) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    if (record == NULL) return nothing();
    return invoices_stored_code(slice, record, field);
}

int32_t invoices_found_day(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    if (record == NULL) return 0;
    return eutime_local_day(record->seen_utc, CLUB_UTC_OFFSET_S);
}

int32_t invoices_date(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    if (record == NULL) return 0;
    return record->issued_day != 0 ? record->issued_day : invoices_found_day(slice, invoice);
}

int32_t invoices_due_day(const invoices_slice_t *slice, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    if (record == NULL) return 0;
    if (record->due_day != 0) return record->due_day;
    return record->issued_day != 0 ? record->issued_day + INVOICES_UNPAID_AFTER_DAYS : 0;
}

static bool linked_and_paid(const invoices_record_t *record, const ledger_slice_t *ledger,
                            const invoices_requests_t *requests, uint8_t *pay) {
    uint8_t status;
    switch (record->paid_by) {
    case INVOICES_PAID_BY_REQUEST:
        status = invoices_request_status(requests, record->paid_ref);
        if (status == INVOICES_REQUEST_PAID) *pay = INVOICES_PAY_PAID;
        if (status == INVOICES_REQUEST_REQUESTED) *pay = INVOICES_PAY_REQUESTED;
        return status == INVOICES_REQUEST_PAID || status == INVOICES_REQUEST_REQUESTED;
    case INVOICES_PAID_BY_LEDGER: *pay = INVOICES_PAY_PAID; return invoices_entry_live(ledger, record->paid_ref);
    case INVOICES_PAID_ELSEWHERE: *pay = INVOICES_PAY_PAID; return true;
    default: return false;
    }
}

uint8_t invoices_pay_state(const invoices_slice_t *slice, const ledger_slice_t *ledger,
                           const invoices_requests_t *requests, uint32_t invoice) {
    const invoices_record_t *record = read_record(slice, invoice);
    uint8_t pay = INVOICES_PAY_UNPAID;
    if (record == NULL || record->kind == INVOICES_KIND_CREDIT_NOTE) return INVOICES_PAY_NOT_PAYABLE;
    if (linked_and_paid(record, ledger, requests, &pay)) return pay;
    if ((record->flags & INVOICES_FLAG_PRINTED_PAID) != 0) return INVOICES_PAY_PAID;
    return INVOICES_PAY_UNPAID;
}
