#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argcode/argcode.h"
#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

static core_str_t nothing(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

const money_invoices_record *money_invoices_record_of(const money_invoices_slice *slice, uint32_t invoice) {
    if (slice == NULL || invoice == 0 || invoice > money_invoices_used(slice)) return NULL;
    return &slice->records[invoice - 1u];
}

bool money_invoices_exists(const money_invoices_slice *slice, uint32_t invoice) {
    return money_invoices_record_of(slice, invoice) != NULL;
}

uint32_t money_invoices_count(const money_invoices_slice *slice) {
    return slice == NULL ? 0 : money_invoices_used(slice);
}

uint32_t money_invoices_by_checksum(const money_invoices_slice *slice, const uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    if (slice == NULL || checksum == NULL) return 0;
    for (uint32_t invoice = 1; invoice <= money_invoices_used(slice); invoice++) {
        if (memcmp(slice->records[invoice - 1u].checksum, checksum, INVOICES_CHECKSUM_BYTES) == 0) return invoice;
    }
    return 0;
}

uint8_t money_invoices_state_of(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    if (record == NULL) return 0;
    if (record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) return INVOICES_NOT_INVOICE;
    if (record->verdict == MONEY_INVOICES_VERDICT_INVOICE || record->corrected != 0) return INVOICES_READ;
    return record->reader_state;
}

static const money_invoices_record *read_record(const money_invoices_slice *slice, uint32_t invoice) {
    return money_invoices_state_of(slice, invoice) == INVOICES_READ ? money_invoices_record_of(slice, invoice) : NULL;
}

int64_t money_invoices_gross_cents(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = read_record(slice, invoice);
    int64_t euro = 0;
    if (record == NULL || !euro_from_cents(record->gross_cents, record->currency, &euro)) return 0;
    if (record->kind == INVOICES_KIND_CREDIT_NOTE && euro > 0) return -euro;
    return euro;
}

core_str_t money_invoices_code(const money_invoices_slice *slice, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    if (record == NULL) return nothing();
    return money_invoices_stored_code(slice, record, field);
}

core_str_t money_invoices_iban_of(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = read_record(slice, invoice);
    core_str_t iban;
    if (record == NULL) return nothing();
    iban = money_invoices_stored_code(slice, record, INVOICES_FIELD_IBAN);
    return argcode_iban_valid(iban) ? iban : nothing();
}

static const money_invoices_text *text_ref(const money_invoices_slice *slice, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    uint8_t slot = money_invoices_slot_of(field);
    if (record == NULL || slot == MONEY_INVOICES_NO_SLOT) return NULL;
    return &record->text[slot];
}

core_str_t money_invoices_text_of(const money_invoices_slice *slice, uint32_t invoice, uint8_t field) {
    const money_invoices_text *ref = text_ref(slice, invoice, field);
    if (ref == NULL || ref->length == 0 || ref->offset > MONEY_INVOICES_POOL_BYTES) return nothing();
    if (ref->length > MONEY_INVOICES_POOL_BYTES - ref->offset) return nothing();
    return (core_str_t){(const char *)(slice->pool + ref->offset), ref->length};
}

uint32_t money_invoices_text_capacity(const money_invoices_slice *slice, uint32_t invoice, uint8_t field) {
    const money_invoices_text *ref = text_ref(slice, invoice, field);
    if (ref == NULL || ref->offset > MONEY_INVOICES_POOL_BYTES) return 0;
    return ref->capacity <= MONEY_INVOICES_POOL_BYTES - ref->offset ? ref->capacity : 0;
}

int32_t money_invoices_found_day(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    if (record == NULL) return 0;
    return eutime_local_day(record->seen_utc, MONEY_INVOICES_UTC_OFFSET_S);
}

int32_t money_invoices_date(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    if (record == NULL) return 0;
    return record->issued_day != 0 ? record->issued_day : money_invoices_found_day(slice, invoice);
}

int32_t money_invoices_due_day(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    int64_t due;
    if (record == NULL) return 0;
    if (record->due_day != 0) return record->due_day;
    if (record->issued_day == 0) return 0;
    due = (int64_t)record->issued_day + MONEY_INVOICES_UNPAID_AFTER_DAYS;
    return due > INT32_MAX ? INT32_MAX : (int32_t)due;
}
