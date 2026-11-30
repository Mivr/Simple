#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static bool vat_number_len_ok(uint8_t len) {
    return len == 0 || (len >= INVOICES_VAT_NO_MIN && len <= INVOICES_VAT_NO_MAX);
}

static bool confidence_ok(const uint8_t *confidence) {
    size_t field;
    for (field = 0; field < INVOICES_FIELDS; field++) {
        if (confidence[field] > INVOICES_CONFIDENCE_MAX) return false;
    }
    return true;
}

static bool kind_ok(uint8_t kind) {
    return kind >= INVOICES_KIND_INVOICE && kind <= INVOICES_KIND_PROFORMA;
}

static bool read_fields_ok(const invoices_reading_t *reading) {
    if (!kind_ok(reading->kind) || reading->method > INVOICES_METHOD_OTHER) return false;
    if ((reading->flags & ~(INVOICES_FLAG_PRINTED_PAID | INVOICES_FLAG_CLAUDE)) != 0) return false;
    if (reading->currency > INVOICES_CURRENCY_MAX || !confidence_ok(reading->confidence)) return false;
    if (reading->supplier_len > INVOICES_SUPPLIER_MAX || reading->number_len > INVOICES_NUMBER_MAX) return false;
    if (!vat_number_len_ok(reading->vat_no_len) || reading->note_len > INVOICES_NOTE_MAX) return false;
    return (reading->codes & ~INVOICES_MASK_CODES) == 0;
}

static bool values_zero(const invoices_reading_t *reading) {
    if (reading->issued_day != 0 || reading->tax_day != 0 || reading->due_day != 0) return false;
    if (reading->net_cents != 0 || reading->vat_cents != 0 || reading->gross_cents != 0) return false;
    if (reading->currency != 0 || reading->kind != 0 || reading->method != 0) return false;
    if (reading->codes != 0 || reading->review != 0) return false;
    if (reading->supplier_len != 0 || reading->number_len != 0 || reading->vat_no_len != 0) return false;
    return invoices_zero(reading->confidence, sizeof reading->confidence);
}

static bool other_fields_ok(const invoices_reading_t *reading) {
    if (!values_zero(reading) || (reading->flags & ~INVOICES_FLAG_CLAUDE) != 0) return false;
    return reading->note_len >= 1 && reading->note_len <= INVOICES_NOTE_MAX;
}

static bool reading_fields_ok(const invoices_reading_t *reading) {
    if (reading->invoice == 0 || reading->outcome < INVOICES_READ || reading->outcome > INVOICES_SKIPPED) return false;
    if (reading->fields != 0 || reading->person != 0 || reading->decided_utc != 0) return false;
    return reading->outcome == INVOICES_READ ? read_fields_ok(reading) : other_fields_ok(reading);
}

static bool days_ok(const invoices_reading_t *reading) {
    return invoices_day_ok(reading->issued_day) && invoices_day_ok(reading->tax_day) &&
           invoices_day_ok(reading->due_day);
}

static bool amounts_ok(const invoices_reading_t *reading) {
    return invoices_amount_ok(reading->net_cents) && invoices_amount_ok(reading->vat_cents) &&
           invoices_amount_ok(reading->gross_cents);
}

static uint8_t values_problem(const invoices_reading_t *reading) {
    if (!days_ok(reading)) return INVOICES_REJECT_BAD_DATE;
    if (!amounts_ok(reading)) return INVOICES_REJECT_BAD_AMOUNT;
    return INVOICES_VALID;
}

uint8_t invoices_reading_problem(const invoices_reading_t *reading) {
    if (!reading_fields_ok(reading)) return INVOICES_REJECT_BAD_FIELD;
    return values_problem(reading);
}

int64_t invoices_number(const invoices_reading_t *reading, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER: return reading->supplier_len;
    case INVOICES_FIELD_VAT_NO: return reading->vat_no_len;
    case INVOICES_FIELD_NUMBER: return reading->number_len;
    case INVOICES_FIELD_ISSUED: return reading->issued_day;
    case INVOICES_FIELD_TAX_EVENT: return reading->tax_day;
    case INVOICES_FIELD_DUE: return reading->due_day;
    case INVOICES_FIELD_NET: return reading->net_cents;
    case INVOICES_FIELD_VAT: return reading->vat_cents;
    case INVOICES_FIELD_GROSS: return reading->gross_cents;
    case INVOICES_FIELD_CURRENCY: return reading->currency;
    case INVOICES_FIELD_METHOD: return reading->method;
    case INVOICES_FIELD_KIND: return reading->kind;
    case INVOICES_FIELD_PRINTED_PAID: return reading->flags & INVOICES_FLAG_PRINTED_PAID;
    default: return reading->codes & invoices_bit(field);
    }
}

invoices_reading_t invoices_record_reading(const invoices_record_t *record) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.issued_day = record->issued_day;
    reading.tax_day = record->tax_day;
    reading.due_day = record->due_day;
    reading.net_cents = record->net_cents;
    reading.vat_cents = record->vat_cents;
    reading.gross_cents = record->gross_cents;
    reading.currency = record->currency;
    reading.outcome = record->reader_state;
    reading.kind = record->kind;
    reading.method = record->method;
    reading.flags = record->flags;
    reading.review = record->review;
    memcpy(reading.confidence, record->confidence, sizeof reading.confidence);
    return reading;
}

static bool set_field_ok(const invoices_reading_t *correction, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_KIND: return kind_ok(correction->kind);
    case INVOICES_FIELD_METHOD: return correction->method <= INVOICES_METHOD_OTHER;
    case INVOICES_FIELD_CURRENCY: return correction->currency <= INVOICES_CURRENCY_MAX;
    case INVOICES_FIELD_SUPPLIER: return correction->supplier_len <= INVOICES_SUPPLIER_MAX;
    case INVOICES_FIELD_NUMBER: return correction->number_len <= INVOICES_NUMBER_MAX;
    case INVOICES_FIELD_VAT_NO: return vat_number_len_ok(correction->vat_no_len);
    default: return true;
    }
}

static bool every_field_ok(const invoices_reading_t *correction) {
    uint8_t field;
    for (field = 1; field <= INVOICES_FIELDS; field++) {
        bool given = (correction->fields & invoices_bit(field)) != 0;
        if (given ? !set_field_ok(correction, field) : invoices_number(correction, field) != 0) return false;
    }
    return true;
}

static bool correction_fields_ok(const invoices_reading_t *correction) {
    if (correction->invoice == 0 || correction->outcome != 0 || correction->review != 0) return false;
    if (!invoices_zero(correction->confidence, sizeof correction->confidence)) return false;
    if (correction->fields == 0 || correction->person == 0 || correction->decided_utc <= 0) return false;
    if (correction->note_len != 0 || (correction->flags & ~INVOICES_FLAG_PRINTED_PAID) != 0) return false;
    if ((correction->codes & ~(correction->fields & INVOICES_MASK_CODES)) != 0) return false;
    return every_field_ok(correction);
}

uint8_t invoices_correct_problem(const invoices_reading_t *correction) {
    if (!correction_fields_ok(correction)) return INVOICES_REJECT_BAD_FIELD;
    return values_problem(correction);
}
