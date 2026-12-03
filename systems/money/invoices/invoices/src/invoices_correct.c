#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

enum { INVOICES_NUMBERS = INVOICES_FIELDS + 1, INVOICES_FIRST_NUMBER = MONEY_INVOICES_FIELD_ISSUED };

static uint16_t invoices_bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static void invoices_numbers_of(const invoices_correct *correct, int64_t numbers[INVOICES_NUMBERS]) {
    numbers[0] = 0;
    numbers[INVOICES_FIELD_SUPPLIER] = correct->supplier_len;
    numbers[INVOICES_FIELD_EIK] = correct->eik_len;
    numbers[INVOICES_FIELD_VAT_NO] = correct->vat_no_len;
    numbers[INVOICES_FIELD_IBAN] = correct->iban_len;
    numbers[INVOICES_FIELD_BIC] = correct->bic_len;
    numbers[INVOICES_FIELD_NUMBER] = correct->number_len;
    numbers[MONEY_INVOICES_FIELD_ISSUED] = correct->issued_day;
    numbers[MONEY_INVOICES_FIELD_TAX_EVENT] = correct->tax_day;
    numbers[MONEY_INVOICES_FIELD_DUE] = correct->due_day;
    numbers[MONEY_INVOICES_FIELD_NET] = correct->net_cents;
    numbers[MONEY_INVOICES_FIELD_VAT] = correct->vat_cents;
    numbers[MONEY_INVOICES_FIELD_GROSS] = correct->gross_cents;
    numbers[MONEY_INVOICES_FIELD_CURRENCY] = correct->currency;
    numbers[MONEY_INVOICES_FIELD_METHOD] = correct->method;
    numbers[MONEY_INVOICES_FIELD_KIND] = correct->kind;
    numbers[MONEY_INVOICES_FIELD_PRINTED_PAID] = correct->flags & INVOICES_FLAG_PRINTED_PAID;
}

static void invoices_stored_numbers(const money_invoices_record *record, int64_t numbers[INVOICES_NUMBERS]) {
    memset(numbers, 0, sizeof(int64_t) * INVOICES_NUMBERS);
    numbers[MONEY_INVOICES_FIELD_ISSUED] = record->issued_day;
    numbers[MONEY_INVOICES_FIELD_TAX_EVENT] = record->tax_day;
    numbers[MONEY_INVOICES_FIELD_DUE] = record->due_day;
    numbers[MONEY_INVOICES_FIELD_NET] = record->net_cents;
    numbers[MONEY_INVOICES_FIELD_VAT] = record->vat_cents;
    numbers[MONEY_INVOICES_FIELD_GROSS] = record->gross_cents;
    numbers[MONEY_INVOICES_FIELD_CURRENCY] = record->currency;
    numbers[MONEY_INVOICES_FIELD_METHOD] = record->method;
    numbers[MONEY_INVOICES_FIELD_KIND] = record->kind;
    numbers[MONEY_INVOICES_FIELD_PRINTED_PAID] = record->flags & INVOICES_FLAG_PRINTED_PAID;
}

static bool invoices_set_field_ok(const invoices_correct *correct, uint8_t field) {
    switch (field) {
    case MONEY_INVOICES_FIELD_KIND: return correct->kind >= INVOICES_KIND_INVOICE && correct->kind <= INVOICES_KIND_PROFORMA;
    case MONEY_INVOICES_FIELD_METHOD: return correct->method <= INVOICES_METHOD_OTHER;
    case MONEY_INVOICES_FIELD_CURRENCY: return correct->currency <= INVOICES_CURRENCY_MAX;
    case INVOICES_FIELD_VAT_NO: return correct->vat_no_len == 0u || correct->vat_no_len >= INVOICES_HANDLED_VAT_NO_MIN;
    default: return true;
    }
}

static bool invoices_every_field_ok(const invoices_correct *correct) {
    int64_t numbers[INVOICES_NUMBERS];
    invoices_numbers_of(correct, numbers);
    for (uint8_t field = 1; field <= INVOICES_FIELDS; field++) {
        bool given = (correct->fields & invoices_bit(field)) != 0;
        if (given ? !invoices_set_field_ok(correct, field) : numbers[field] != 0) return false;
    }
    return true;
}

static bool invoices_correct_fields_ok(const invoices_correct *correct, int64_t seconds) {
    if (correct->invoice == 0u || correct->fields == 0u || correct->call.ticket.person == 0u || seconds <= 0) return false;
    if ((correct->flags & ~INVOICES_FLAG_PRINTED_PAID) != 0 || !invoices_zero(correct->reserved, sizeof correct->reserved)) {
        return false;
    }
    return invoices_every_field_ok(correct);
}

static bool invoices_correct_texts_ok(const invoices_correct *correct, const invoices_texts *texts) {
    if (!invoices_code_ok(INVOICES_FIELD_EIK, correct->eik, correct->eik_len)) return false;
    if (!invoices_code_ok(INVOICES_FIELD_BIC, correct->bic, correct->bic_len)) return false;
    if (!invoices_code_ok(INVOICES_FIELD_IBAN, correct->iban, correct->iban_len)) return false;
    if (!invoices_text_ok(texts->part[0]) || !invoices_text_ok(texts->part[1])) return false;
    return invoices_text_ok(texts->part[2]) && invoices_vat_no_ok(texts->part[2]);
}

static bool invoices_changes_nothing(const money_invoices_record *record, const invoices_correct *correct) {
    int64_t given[INVOICES_NUMBERS];
    int64_t stored[INVOICES_NUMBERS];
    uint16_t touches = INVOICES_HANDLED_MASK_TEXTS | MONEY_INVOICES_MASK_CODES;
    if (record->verdict != MONEY_INVOICES_VERDICT_INVOICE || (correct->fields & touches) != 0) return false;
    invoices_numbers_of(correct, given);
    invoices_stored_numbers(record, stored);
    for (uint8_t field = INVOICES_FIRST_NUMBER; field <= INVOICES_FIELDS; field++) {
        if ((correct->fields & invoices_bit(field)) != 0 && given[field] != stored[field]) return false;
    }
    return (record->review & correct->fields) == 0;
}

static uint32_t invoices_correct_need(const money_invoices_slice *slice, const invoices_correct *correct) {
    uint32_t need = 0;
    if ((correct->fields & invoices_bit(INVOICES_FIELD_SUPPLIER)) != 0) {
        need += invoices_need(slice, correct->invoice, INVOICES_FIELD_SUPPLIER, correct->supplier_len);
    }
    if ((correct->fields & invoices_bit(INVOICES_FIELD_NUMBER)) != 0) {
        need += invoices_need(slice, correct->invoice, INVOICES_FIELD_NUMBER, correct->number_len);
    }
    if ((correct->fields & invoices_bit(INVOICES_FIELD_VAT_NO)) != 0) {
        need += invoices_need(slice, correct->invoice, INVOICES_FIELD_VAT_NO, correct->vat_no_len);
    }
    return need;
}

static uint8_t invoices_correct_standing(const invoices_sources *reads, const invoices_correct *correct) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, correct->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if ((correct->fields & INVOICES_HANDLED_MASK_PAYMENT) != 0 && invoices_request_active(reads, record)) {
        return INVOICES_REJECT_REQUEST_ACTIVE;
    }
    if (invoices_changes_nothing(record, correct)) return INVOICES_UNCHANGED;
    if (invoices_text_free(reads->invoices) < invoices_correct_need(reads->invoices, correct)) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

static uint8_t invoices_correct_problem(const invoices_sources *reads, const invoices_correct *correct,
                                        const invoices_texts *texts, int64_t seconds) {
    if (!invoices_correct_fields_ok(correct, seconds) || !invoices_correct_texts_ok(correct, texts)) {
        return INVOICES_REJECT_BAD_FIELD;
    }
    if (!invoices_day_ok(correct->issued_day) || !invoices_day_ok(correct->tax_day) || !invoices_day_ok(correct->due_day)) {
        return INVOICES_REJECT_BAD_DATE;
    }
    if (!invoices_amount_ok(correct->net_cents) || !invoices_amount_ok(correct->vat_cents) ||
        !invoices_amount_ok(correct->gross_cents)) {
        return INVOICES_REJECT_BAD_AMOUNT;
    }
    return invoices_correct_standing(reads, correct);
}

static invoices_corrected invoices_corrected_of(const invoices_correct *correct) {
    invoices_corrected made = {.invoice = correct->invoice, .person = correct->call.ticket.person,
                               .issued_day = correct->issued_day, .tax_day = correct->tax_day, .due_day = correct->due_day,
                               .net_cents = correct->net_cents, .vat_cents = correct->vat_cents,
                               .gross_cents = correct->gross_cents, .fields = correct->fields, .currency = correct->currency,
                               .supplier_len = correct->supplier_len, .number_len = correct->number_len,
                               .vat_no_len = correct->vat_no_len, .kind = correct->kind, .method = correct->method,
                               .flags = correct->flags, .eik_len = correct->eik_len, .bic_len = correct->bic_len,
                               .iban_len = correct->iban_len};
    memcpy(made.eik, correct->eik, correct->eik_len);
    memcpy(made.bic, correct->bic, correct->bic_len);
    memcpy(made.iban, correct->iban, correct->iban_len);
    return made;
}

static uint8_t invoices_correct_emit(ev_out *out, const money_invoices_slice *slice, const invoices_correct *correct,
                                     const invoices_texts *texts) {
    invoices_corrected made = invoices_corrected_of(correct);
    uint32_t tail_bytes = (uint32_t)correct->supplier_len + correct->number_len + correct->vat_no_len;
    const money_invoices_record *record = money_invoices_record_of(slice, correct->invoice);
    uint8_t flags = record != NULL && record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE ? INVOICES_LIST_WAS_MARKED : 0;
    if (invoices_iban_lost(slice, correct->iban, correct->iban_len)) {
        made.iban_len = 0;
        memset(made.iban, 0, sizeof made.iban);
        made.text_missing = INVOICES_MISSING_IBAN;
        flags |= INVOICES_LIST_IBANS_FULL;
    }
    if (!invoices_commit_tail(out, invoices_emit_corrected(out, &made, tail_bytes), texts)) return UINT8_MAX;
    return flags;
}

static uint8_t invoices_correct_check(const ev_view *view, const invoices_correct *correct, invoices_texts *texts) {
    uint16_t lengths[3] = {correct->supplier_len, correct->number_len, correct->vat_no_len};
    if (correct->supplier_len > INVOICES_SUPPLIER_MAX || correct->number_len > INVOICES_NUMBER_MAX ||
        correct->vat_no_len > INVOICES_VAT_NO_MAX || !invoices_split(view, lengths, 3, texts)) {
        return INVOICES_REJECT_BAD_FIELD;
    }
    return INVOICES_VALID;
}

void invoices_on_correct(const ev_view *view, const ev_head *head, const invoices_correct *event, ev_out *out) {
    invoices_sources reads;
    invoices_texts texts = {.count = 0};
    invoices_request request = {.invoice = event->invoice, .command = INVOICES_COMMAND_CORRECT};
    invoices_answered_list answer;
    uint8_t problem;
    uint8_t flags = 0;
    if (!invoices_sources_of(view, &reads) || !invoices_call_holds(&event->call)) return;
    problem = invoices_correct_check(view, event, &texts);
    if (problem == INVOICES_VALID) problem = invoices_correct_problem(&reads, event, &texts, invoices_seconds(head));
    if (problem == INVOICES_VALID) flags = invoices_correct_emit(out, reads.invoices, event, &texts);
    if (flags == UINT8_MAX || !invoices_refused(out, &request, problem)) return;
    answer = invoices_list_answer(&event->call, event->invoice, problem);
    answer.given = event->fields;
    answer.flags = flags;
    (void)invoices_emit_answered_list(out, &answer);
}
