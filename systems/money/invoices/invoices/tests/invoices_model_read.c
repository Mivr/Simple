#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_model.h"

enum { SLOT_SUPPLIER = 0, SLOT_VAT_NO = 1, SLOT_NUMBER = 2, SLOT_NOTE = 5, TEXTS_OF_READING = 1 | 2 | 4 | 32 };

model_parts model_split(const bench_record *request, uint32_t fixed, const uint16_t *lengths, uint32_t count) {
    model_parts parts;
    uint32_t total = 0;
    memset(&parts, 0, sizeof parts);
    for (uint32_t index = 0; index < count; index++) total += lengths[index];
    parts.split = model_tail_is(request, fixed, total);
    for (uint32_t index = 0, skip = 0; parts.split && index < count; index++) {
        parts.part[index] = model_tail(request, fixed, skip, lengths[index]);
        skip += lengths[index];
    }
    return parts;
}

bool model_parts_ok(const model_parts *parts, uint32_t count, uint32_t vat_index) {
    for (uint32_t index = 0; index < count; index++) {
        if (!model_text_ok(parts->part[index])) return false;
    }
    return model_vat_ok(parts->part[vat_index]);
}

bool model_codes_ok(const char *eik, uint32_t eik_len, const char *bic, uint32_t bic_len) {
    return model_code_ok(INVOICES_FIELD_EIK, eik, eik_len) && model_code_ok(INVOICES_FIELD_BIC, bic, bic_len);
}

static uint32_t model_most_confidence(const uint8_t *confidence) {
    uint32_t most = 0;
    for (uint32_t field = 0; field < 16; field++) most = confidence[field] > most ? confidence[field] : most;
    return most;
}

static bool model_read_numbers_ok(const invoices_submit_reading *reading) {
    bool traits = reading->kind >= 1 && reading->kind <= 4 && reading->method <= 4 && (reading->flags & 0xFC) == 0;
    bool codes = reading->eik_len <= 13 && reading->bic_len <= 11 && reading->iban_len <= 34;
    return traits && codes && reading->currency <= 999 && model_most_confidence(reading->confidence) <= 100;
}

static bool model_other_numbers_ok(const invoices_submit_reading *reading) {
    int64_t sum = (int64_t)(reading->issued_day != 0) + (reading->tax_day != 0) + (reading->due_day != 0) +
                  (reading->net_cents != 0) + (reading->vat_cents != 0) + (reading->gross_cents != 0);
    sum += reading->currency + reading->kind + reading->method + reading->review + reading->supplier_len;
    sum += reading->number_len + reading->vat_no_len + reading->eik_len + reading->bic_len + reading->iban_len;
    if (sum != 0 || (reading->flags & ~2) != 0 || reading->note_len < 1) return false;
    return model_zero(reading->confidence, 16);
}

static bool model_reading_frame(const invoices_submit_reading *reading) {
    bool outcome = reading->outcome >= 2 && reading->outcome <= 5;
    return reading->invoice != 0 && outcome && reading->reserved == 0 && model_zero(reading->reserved_tail, 6);
}

static bool model_reading_shape(const invoices_submit_reading *reading, const model_parts *parts) {
    bool numbers = reading->outcome == 2 ? model_read_numbers_ok(reading) : model_other_numbers_ok(reading);
    if (!model_reading_frame(reading) || !numbers || !model_parts_ok(parts, 4, 2)) return false;
    return model_codes_ok(reading->eik, reading->eik_len, reading->bic, reading->bic_len) &&
           model_code_ok(INVOICES_FIELD_IBAN, reading->iban, reading->iban_len);
}

static bool model_same_numbers(const money_invoices_record *record, const invoices_submit_reading *reading) {
    int32_t stored[6] = {record->issued_day, record->tax_day, record->due_day, record->net_cents, record->vat_cents,
                         record->gross_cents};
    int32_t given[6] = {reading->issued_day, reading->tax_day, reading->due_day, reading->net_cents, reading->vat_cents,
                        reading->gross_cents};
    return memcmp(stored, given, sizeof stored) == 0 && memcmp(record->confidence, reading->confidence, 16) == 0;
}

static bool model_same(const money_invoices_record *record, const invoices_submit_reading *reading) {
    uint32_t stored[6] = {record->reader_state, record->flags, record->review, record->currency, record->method, record->kind};
    uint32_t given[6] = {reading->outcome, reading->flags, reading->review, reading->currency, reading->method, reading->kind};
    return memcmp(stored, given, sizeof stored) == 0 && model_same_numbers(record, reading);
}

static uint32_t model_reading_need(const money_invoices_slice *slice, const invoices_submit_reading *reading) {
    return model_need(slice, reading->invoice, SLOT_SUPPLIER, reading->supplier_len) +
           model_need(slice, reading->invoice, SLOT_NUMBER, reading->number_len) +
           model_need(slice, reading->invoice, SLOT_VAT_NO, reading->vat_no_len) +
           model_need(slice, reading->invoice, SLOT_NOTE, reading->note_len);
}

static uint8_t model_reading_standing(const money_invoices_slice *slice, const invoices_submit_reading *reading) {
    const money_invoices_record *record = model_record(slice, reading->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->verdict != 0 || record->corrected != 0) return INVOICES_REJECT_PERSON_DECIDED;
    if (record->reader_state != INVOICES_NEW && model_same(record, reading)) return MODEL_SAME;
    if (record->reader_state == INVOICES_READ || record->reader_state == INVOICES_NOT_INVOICE) {
        return INVOICES_REJECT_ALREADY_READ;
    }
    return model_free(slice) < model_reading_need(slice, reading) ? INVOICES_REJECT_TEXTS_FULL : MODEL_VALID;
}

uint8_t model_values_problem(const int32_t *days, const int32_t *cents) {
    for (uint32_t index = 0; index < 3; index++) {
        if (!invoices_model_day_ok(days[index])) return INVOICES_REJECT_BAD_DATE;
    }
    for (uint32_t index = 0; index < 3; index++) {
        if (!model_cents_ok(cents[index])) return INVOICES_REJECT_BAD_AMOUNT;
    }
    return MODEL_VALID;
}

static uint8_t model_reading_problem(const model_run *run, const invoices_submit_reading *reading, const model_parts *parts) {
    int32_t days[3] = {reading->issued_day, reading->tax_day, reading->due_day};
    int32_t cents[3] = {reading->net_cents, reading->vat_cents, reading->gross_cents};
    bool lengths = reading->supplier_len <= 120 && reading->number_len <= 32 && reading->vat_no_len <= 14 &&
                   reading->note_len <= 160;
    uint8_t problem;
    if (!lengths || !parts->split || !model_reading_shape(reading, parts)) return INVOICES_REJECT_BAD_FIELD;
    problem = model_values_problem(days, cents);
    return problem != MODEL_VALID ? problem : model_reading_standing(run->world->invoices, reading);
}

static void model_reading_numbers(invoices_reading_set *made, const invoices_submit_reading *reading) {
    made->invoice = reading->invoice;
    made->issued_day = reading->issued_day;
    made->tax_day = reading->tax_day;
    made->due_day = reading->due_day;
    made->net_cents = reading->net_cents;
    made->vat_cents = reading->vat_cents;
    made->gross_cents = reading->gross_cents;
    made->currency = reading->currency;
    made->review = reading->review;
    made->supplier_len = reading->supplier_len;
    made->number_len = reading->number_len;
    made->vat_no_len = reading->vat_no_len;
    made->note_len = reading->note_len;
    made->outcome = reading->outcome;
    made->kind = reading->kind;
    made->method = reading->method;
    made->flags = reading->flags;
    memcpy(made->confidence, reading->confidence, 16);
}

static void model_reading_fact(const model_run *run, const invoices_submit_reading *reading, const model_parts *parts) {
    invoices_reading_set made;
    memset(&made, 0, sizeof made);
    model_reading_numbers(&made, reading);
    made.eik_len = reading->eik_len;
    made.bic_len = reading->bic_len;
    memcpy(made.eik, reading->eik, reading->eik_len);
    memcpy(made.bic, reading->bic, reading->bic_len);
    if (model_iban_lost(run->world->invoices, reading->iban, reading->iban_len)) {
        made.text_missing = 16;
    } else {
        made.iban_len = reading->iban_len;
        memcpy(made.iban, reading->iban, reading->iban_len);
    }
    invoices_model_put(run->output, INVOICES_READING_SET, &made, sizeof made);
    for (uint32_t index = 0; index < 4; index++) invoices_model_put_text(run->output, parts->part[index]);
}

static uint8_t model_same_flags(const model_run *run, const invoices_submit_reading *reading) {
    const money_invoices_record *record = model_record(run->world->invoices, reading->invoice);
    uint8_t flags = (record->text_missing & TEXTS_OF_READING) != 0 ? INVOICES_FILES_TEXT_INCOMPLETE : 0;
    if ((record->text_missing & 128) != 0 && model_iban_lost(run->world->invoices, reading->iban, reading->iban_len)) {
        flags |= INVOICES_FILES_IBANS_FULL;
    }
    return flags;
}

static void model_reading_outputs(const model_run *run, const invoices_submit_reading *reading, const model_parts *parts,
                                  invoices_answered_files *answer) {
    uint8_t problem = model_reading_problem(run, reading, parts);
    bool lost = model_iban_lost(run->world->invoices, reading->iban, reading->iban_len);
    if (problem == MODEL_SAME) {
        answer->result = INVOICES_RESULT_UNCHANGED;
        answer->flags = model_same_flags(run, reading);
    } else if (problem == MODEL_VALID) {
        answer->flags = lost ? INVOICES_FILES_IBANS_FULL : 0;
        model_reading_fact(run, reading, parts);
    } else {
        model_reject(run->output, reading->invoice, 0, INVOICES_COMMAND_PUT_READING);
        model_reason(run->output, problem);
        answer->outcome = INVOICES_OUTCOME_REFUSED;
        answer->result = INVOICES_RESULT_NONE;
        answer->refusal = problem;
    }
}

void model_reading(const model_run *run) {
    static invoices_submit_reading reading;
    static invoices_answered_files answer;
    uint16_t lengths[4];
    model_parts parts;
    memcpy(&reading, run->request->bytes, sizeof reading);
    if (!model_call_ok(&reading.call)) return;
    lengths[0] = reading.supplier_len;
    lengths[1] = reading.number_len;
    lengths[2] = reading.vat_no_len;
    lengths[3] = reading.note_len;
    parts = model_split(run->request, sizeof reading, lengths, 4);
    memset(&answer, 0, sizeof answer);
    answer.call = reading.call;
    answer.invoice = model_clamp(reading.invoice, 8192);
    answer.reading_state = reading.outcome >= 2 && reading.outcome <= 5 ? reading.outcome : 0;
    answer.outcome = INVOICES_OUTCOME_DONE;
    answer.result = INVOICES_RESULT_DONE;
    model_reading_outputs(run, &reading, &parts, &answer);
    invoices_model_put(run->output, INVOICES_ANSWERED_FILES, &answer, sizeof answer);
}
