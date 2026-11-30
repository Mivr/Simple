#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static bool same_reading(const invoices_record_t *record, const invoices_reading_t *reading) {
    invoices_reading_t stored = invoices_record_reading(record);
    uint8_t field;
    if (stored.outcome != reading->outcome || stored.flags != reading->flags || stored.review != reading->review) {
        return false;
    }
    for (field = INVOICES_FIELD_ISSUED; field <= INVOICES_FIELD_KIND; field++) {
        if (invoices_number(&stored, field) != invoices_number(reading, field)) return false;
    }
    return memcmp(stored.confidence, reading->confidence, sizeof stored.confidence) == 0;
}

static uint32_t reading_text_bytes(const invoices_reading_t *reading) {
    return (uint32_t)reading->supplier_len + reading->number_len + reading->vat_no_len + reading->note_len;
}

static uint8_t reading_standing(const invoices_view_t *view, const invoices_reading_t *reading) {
    const invoices_record_t *record = invoices_record(view->slice, reading->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->verdict != INVOICES_VERDICT_NONE || record->corrected != 0) return INVOICES_REJECT_PERSON_DECIDED;
    if (record->reader_state != INVOICES_NEW && same_reading(record, reading)) return INVOICES_NOTHING;
    if (record->reader_state == INVOICES_READ || record->reader_state == INVOICES_NOT_INVOICE) {
        return INVOICES_REJECT_ALREADY_READ;
    }
    if (invoices_pool_free(view->texts) < reading_text_bytes(reading)) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

void invoices_react_reading(const invoices_view_t *view, const ev_t *command, rx_emit_t *out) {
    invoices_reading_t reading;
    uint8_t problem;
    if (!ev_get(command, invoices_row(INVOICES_PUT_READING), &reading, sizeof reading)) return;
    problem = invoices_reading_problem(&reading);
    if (problem == INVOICES_VALID) problem = reading_standing(view, &reading);
    if (problem == INVOICES_NOTHING) return;
    if (problem != INVOICES_VALID) {
        invoices_refuse_invoice(out, command, reading.invoice, problem);
        return;
    }
    invoices_emit(out, command, INVOICES_READING_SET, &reading, sizeof reading);
}

static bool numbers_equal(const invoices_record_t *record, const invoices_reading_t *correction) {
    invoices_reading_t stored = invoices_record_reading(record);
    uint8_t field;
    for (field = INVOICES_FIELD_ISSUED; field <= INVOICES_FIELDS; field++) {
        if ((correction->fields & invoices_bit(field)) == 0) continue;
        if (invoices_number(&stored, field) != invoices_number(correction, field)) return false;
    }
    return true;
}

static bool correction_changes_nothing(const invoices_record_t *record, const invoices_reading_t *correction) {
    if (record->verdict != INVOICES_VERDICT_INVOICE) return false;
    if ((correction->fields & (INVOICES_MASK_TEXTS | INVOICES_MASK_CODES)) != 0) return false;
    return numbers_equal(record, correction) && (record->review & correction->fields) == 0;
}

static uint32_t correction_text_bytes(const invoices_reading_t *correction) {
    return (uint32_t)correction->supplier_len + correction->number_len + correction->vat_no_len;
}

static uint8_t correct_standing(const invoices_view_t *view, const invoices_reading_t *correction) {
    const invoices_record_t *record = invoices_record(view->slice, correction->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if ((correction->fields & INVOICES_MASK_PAYMENT) != 0 && invoices_request_active(record, &view->requests)) {
        return INVOICES_REJECT_REQUEST_ACTIVE;
    }
    if (correction_changes_nothing(record, correction)) return INVOICES_NOTHING;
    if (invoices_pool_free(view->texts) < correction_text_bytes(correction)) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

void invoices_react_correct(const invoices_view_t *view, const ev_t *command, rx_emit_t *out) {
    invoices_reading_t correction;
    uint8_t problem;
    if (!ev_get(command, invoices_row(INVOICES_CORRECT), &correction, sizeof correction)) return;
    problem = invoices_correct_problem(&correction);
    if (problem == INVOICES_VALID) problem = correct_standing(view, &correction);
    if (problem == INVOICES_NOTHING) return;
    if (problem != INVOICES_VALID) {
        invoices_refuse_invoice(out, command, correction.invoice, problem);
        return;
    }
    invoices_emit(out, command, INVOICES_CORRECTED, &correction, sizeof correction);
}
