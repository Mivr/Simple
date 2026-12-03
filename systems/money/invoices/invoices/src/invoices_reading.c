#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

enum {
    INVOICES_READING_TEXTS = MONEY_INVOICES_MISSING_SUPPLIER | MONEY_INVOICES_MISSING_NUMBER | MONEY_INVOICES_MISSING_VAT_NO |
                             MONEY_INVOICES_MISSING_READER_NOTE
};

static bool invoices_confidence_ok(const uint8_t *confidence) {
    for (uint32_t field = 0; field < INVOICES_FIELDS; field++) {
        if (confidence[field] > INVOICES_CONFIDENCE_MAX) return false;
    }
    return true;
}

static bool invoices_read_values_ok(const invoices_submit_reading *reading) {
    if (reading->kind < INVOICES_KIND_INVOICE || reading->kind > INVOICES_KIND_PROFORMA) return false;
    if (reading->method > INVOICES_METHOD_OTHER || (reading->flags & ~INVOICES_FLAGS_ALL) != 0) return false;
    if (reading->currency > INVOICES_CURRENCY_MAX || !invoices_confidence_ok(reading->confidence)) return false;
    if (reading->eik_len > INVOICES_EIK_MAX || reading->bic_len > INVOICES_BIC_MAX) return false;
    return reading->iban_len <= INVOICES_IBAN_MAX;
}

static bool invoices_other_values_ok(const invoices_submit_reading *reading) {
    uint32_t days = (uint32_t)(reading->issued_day | reading->tax_day | reading->due_day);
    uint32_t amounts = (uint32_t)(reading->net_cents | reading->vat_cents | reading->gross_cents);
    uint32_t traits = (uint32_t)reading->currency | reading->kind | reading->method | reading->review;
    uint32_t lengths = (uint32_t)reading->supplier_len | reading->number_len | reading->vat_no_len;
    uint32_t codes = (uint32_t)reading->eik_len | reading->bic_len | reading->iban_len;
    if ((days | amounts | traits | lengths | codes) != 0u || (reading->flags & ~INVOICES_FLAG_CLAUDE) != 0) return false;
    return reading->note_len >= 1u && invoices_zero(reading->confidence, sizeof reading->confidence);
}

static bool invoices_reading_lengths(const invoices_submit_reading *reading) {
    if (reading->supplier_len > INVOICES_SUPPLIER_MAX || reading->number_len > INVOICES_NUMBER_MAX) return false;
    return reading->vat_no_len <= INVOICES_VAT_NO_MAX && reading->note_len <= INVOICES_NOTE_MAX;
}

static bool invoices_reading_texts_ok(const invoices_submit_reading *reading, const invoices_texts *texts) {
    for (uint32_t part = 0; part < texts->count; part++) {
        if (!invoices_text_ok(texts->part[part])) return false;
    }
    if (!invoices_vat_no_ok(texts->part[2]) || !invoices_code_ok(INVOICES_FIELD_EIK, reading->eik, reading->eik_len)) {
        return false;
    }
    return invoices_code_ok(INVOICES_FIELD_BIC, reading->bic, reading->bic_len) &&
           invoices_code_ok(INVOICES_FIELD_IBAN, reading->iban, reading->iban_len);
}

static bool invoices_reading_shape(const invoices_submit_reading *reading, const invoices_texts *texts) {
    if (reading->invoice == 0u || reading->outcome < INVOICES_READ || reading->outcome > INVOICES_SKIPPED) return false;
    if (reading->reserved != 0u || !invoices_zero(reading->reserved_tail, sizeof reading->reserved_tail)) return false;
    if (reading->outcome == INVOICES_READ ? !invoices_read_values_ok(reading) : !invoices_other_values_ok(reading)) {
        return false;
    }
    return invoices_reading_texts_ok(reading, texts);
}

static bool invoices_same_values(const money_invoices_record *record, const invoices_submit_reading *reading) {
    uint32_t days = (uint32_t)(record->issued_day ^ reading->issued_day) | (uint32_t)(record->tax_day ^ reading->tax_day) |
                    (uint32_t)(record->due_day ^ reading->due_day);
    uint32_t amounts = (uint32_t)(record->net_cents ^ reading->net_cents) | (uint32_t)(record->vat_cents ^ reading->vat_cents) |
                       (uint32_t)(record->gross_cents ^ reading->gross_cents);
    return days == 0u && amounts == 0u;
}

static bool invoices_same_reading(const money_invoices_record *record, const invoices_submit_reading *reading) {
    if (record->reader_state != reading->outcome || record->flags != reading->flags || record->review != reading->review) {
        return false;
    }
    if (record->currency != reading->currency || record->method != reading->method || record->kind != reading->kind) {
        return false;
    }
    return invoices_same_values(record, reading) && memcmp(record->confidence, reading->confidence, sizeof record->confidence) == 0;
}

static uint32_t invoices_reading_need(const money_invoices_slice *slice, const invoices_submit_reading *reading) {
    uint32_t need = invoices_need(slice, reading->invoice, INVOICES_FIELD_SUPPLIER, reading->supplier_len);
    need += invoices_need(slice, reading->invoice, INVOICES_FIELD_NUMBER, reading->number_len);
    need += invoices_need(slice, reading->invoice, INVOICES_FIELD_VAT_NO, reading->vat_no_len);
    return need + invoices_need(slice, reading->invoice, INVOICES_FIELD_READER_NOTE, reading->note_len);
}

static uint8_t invoices_reading_standing(const money_invoices_slice *slice, const invoices_submit_reading *reading) {
    const money_invoices_record *record = money_invoices_record_of(slice, reading->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->verdict != MONEY_INVOICES_VERDICT_NONE || record->corrected != 0u) return INVOICES_REJECT_PERSON_DECIDED;
    if (record->reader_state != INVOICES_NEW && invoices_same_reading(record, reading)) return INVOICES_UNCHANGED;
    if (record->reader_state == INVOICES_READ || record->reader_state == INVOICES_NOT_INVOICE) {
        return INVOICES_REJECT_ALREADY_READ;
    }
    if (invoices_text_free(slice) < invoices_reading_need(slice, reading)) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

static uint8_t invoices_reading_problem(const money_invoices_slice *slice, const invoices_submit_reading *reading,
                                        const invoices_texts *texts) {
    if (!invoices_reading_shape(reading, texts)) return INVOICES_REJECT_BAD_FIELD;
    if (!invoices_day_ok(reading->issued_day) || !invoices_day_ok(reading->tax_day) || !invoices_day_ok(reading->due_day)) {
        return INVOICES_REJECT_BAD_DATE;
    }
    if (!invoices_amount_ok(reading->net_cents) || !invoices_amount_ok(reading->vat_cents) ||
        !invoices_amount_ok(reading->gross_cents)) {
        return INVOICES_REJECT_BAD_AMOUNT;
    }
    return invoices_reading_standing(slice, reading);
}

static invoices_reading_set invoices_reading_of(const invoices_submit_reading *reading) {
    invoices_reading_set made = {.invoice = reading->invoice, .issued_day = reading->issued_day, .tax_day = reading->tax_day,
                                 .due_day = reading->due_day, .net_cents = reading->net_cents,
                                 .vat_cents = reading->vat_cents, .gross_cents = reading->gross_cents,
                                 .currency = reading->currency, .review = reading->review,
                                 .supplier_len = reading->supplier_len, .number_len = reading->number_len,
                                 .vat_no_len = reading->vat_no_len, .note_len = reading->note_len,
                                 .outcome = reading->outcome, .kind = reading->kind, .method = reading->method,
                                 .flags = reading->flags, .eik_len = reading->eik_len, .bic_len = reading->bic_len,
                                 .iban_len = reading->iban_len};
    memcpy(made.confidence, reading->confidence, sizeof made.confidence);
    memcpy(made.eik, reading->eik, reading->eik_len);
    memcpy(made.bic, reading->bic, reading->bic_len);
    memcpy(made.iban, reading->iban, reading->iban_len);
    return made;
}

static uint8_t invoices_unchanged_flags(const money_invoices_slice *slice, const invoices_submit_reading *reading) {
    const money_invoices_record *record = money_invoices_record_of(slice, reading->invoice);
    uint8_t flags = 0;
    if (record == NULL) return 0;
    if ((record->text_missing & INVOICES_READING_TEXTS) != 0) flags |= INVOICES_FILES_TEXT_INCOMPLETE;
    if ((record->text_missing & MONEY_INVOICES_MISSING_IBAN) != 0 &&
        invoices_iban_lost(slice, reading->iban, reading->iban_len)) {
        flags |= INVOICES_FILES_IBANS_FULL;
    }
    return flags;
}

static uint8_t invoices_reading_emit(ev_out *out, const money_invoices_slice *slice, const invoices_submit_reading *reading,
                                     const invoices_texts *texts) {
    invoices_reading_set made = invoices_reading_of(reading);
    uint32_t tail_bytes = (uint32_t)reading->supplier_len + reading->number_len + reading->vat_no_len + reading->note_len;
    uint8_t flags = 0;
    if (invoices_iban_lost(slice, reading->iban, reading->iban_len)) {
        made.iban_len = 0;
        memset(made.iban, 0, sizeof made.iban);
        made.text_missing = INVOICES_MISSING_IBAN;
        flags = INVOICES_FILES_IBANS_FULL;
    }
    if (!invoices_commit_tail(out, invoices_emit_reading_set(out, &made, tail_bytes), texts)) return UINT8_MAX;
    return flags;
}

static void invoices_reading_answer(ev_out *out, const invoices_submit_reading *reading, uint8_t problem, uint8_t flags) {
    invoices_answered_files answer = {.call = reading->call, .invoice = reading->invoice, .outcome = INVOICES_OUTCOME_DONE,
                                      .result = INVOICES_RESULT_DONE, .flags = flags};
    if (reading->outcome >= INVOICES_READ && reading->outcome <= INVOICES_SKIPPED) answer.reading_state = reading->outcome;
    if (problem == INVOICES_UNCHANGED) answer.result = INVOICES_RESULT_UNCHANGED;
    if (problem != INVOICES_VALID && problem != INVOICES_UNCHANGED) {
        answer.outcome = INVOICES_OUTCOME_REFUSED;
        answer.result = INVOICES_RESULT_NONE;
        answer.refusal = problem;
        answer.flags = 0;
    }
    (void)invoices_answer_files(out, &answer, NULL);
}

static uint8_t invoices_reading_check(const ev_view *view, const money_invoices_slice *slice,
                                      const invoices_submit_reading *reading, invoices_texts *texts) {
    uint16_t lengths[INVOICES_TEXT_PARTS] = {reading->supplier_len, reading->number_len, reading->vat_no_len,
                                             reading->note_len};
    if (!invoices_reading_lengths(reading) || !invoices_split(view, lengths, INVOICES_TEXT_PARTS, texts)) {
        return INVOICES_REJECT_BAD_FIELD;
    }
    return invoices_reading_problem(slice, reading, texts);
}

void invoices_on_submit_reading(const ev_view *view, const ev_head *head, const invoices_submit_reading *event, ev_out *out) {
    const money_invoices_slice *slice = invoices_read_invoices(view);
    invoices_texts texts = {.count = 0};
    invoices_request request = {.invoice = event->invoice, .command = INVOICES_COMMAND_PUT_READING};
    uint8_t problem;
    uint8_t flags = 0;
    (void)head;
    if (slice == NULL || !invoices_call_holds(&event->call)) return;
    problem = invoices_reading_check(view, slice, event, &texts);
    if (problem == INVOICES_VALID) flags = invoices_reading_emit(out, slice, event, &texts);
    if (problem == INVOICES_UNCHANGED) flags = invoices_unchanged_flags(slice, event);
    if (flags == UINT8_MAX || !invoices_refused(out, &request, problem)) return;
    invoices_reading_answer(out, event, problem, flags);
}
