#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_glue.h"
#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

static bool correction_fits(const invoices_corrected *event, ev_bytes tail) {
    uint32_t total = (uint32_t)event->supplier_len + event->number_len + event->vat_no_len;
    if (event->supplier_len > INVOICES_SUPPLIER_MAX || event->number_len > INVOICES_NUMBER_MAX) return false;
    if (event->vat_no_len > INVOICES_VAT_NO_MAX || event->iban_len > INVOICES_IBAN_MAX) return false;
    if (event->eik_len > INVOICES_EIK_MAX || event->bic_len > INVOICES_BIC_MAX) return false;
    return tail.len == total;
}

static bool given(const invoices_corrected *event, uint8_t field) {
    return (event->fields & money_invoices_bit(field)) != 0;
}

static void correct_day(money_invoices_record *record, const invoices_corrected *event, uint8_t field) {
    switch (field) {
    case MONEY_INVOICES_FIELD_ISSUED: record->issued_day = event->issued_day; break;
    case MONEY_INVOICES_FIELD_TAX_EVENT: record->tax_day = event->tax_day; break;
    default: record->due_day = event->due_day; break;
    }
}

static void correct_amount(money_invoices_record *record, const invoices_corrected *event, uint8_t field) {
    switch (field) {
    case MONEY_INVOICES_FIELD_NET: record->net_cents = event->net_cents; break;
    case MONEY_INVOICES_FIELD_VAT: record->vat_cents = event->vat_cents; break;
    default: record->gross_cents = event->gross_cents; break;
    }
}

static void correct_trait(money_invoices_record *record, const invoices_corrected *event, uint8_t field) {
    switch (field) {
    case MONEY_INVOICES_FIELD_CURRENCY: record->currency = event->currency; break;
    case MONEY_INVOICES_FIELD_METHOD: record->method = event->method; break;
    case MONEY_INVOICES_FIELD_KIND: record->kind = event->kind; break;
    default:
        record->flags = (uint8_t)((record->flags & ~INVOICES_FLAG_PRINTED_PAID) | (event->flags & INVOICES_FLAG_PRINTED_PAID));
        break;
    }
}

static void correct_number(money_invoices_record *record, const invoices_corrected *event, uint8_t field) {
    if (field <= MONEY_INVOICES_FIELD_DUE) {
        correct_day(record, event, field);
    } else if (field <= MONEY_INVOICES_FIELD_GROSS) {
        correct_amount(record, event, field);
    } else {
        correct_trait(record, event, field);
    }
}

static void correct_numbers(money_invoices_record *record, const invoices_corrected *event) {
    for (uint8_t field = MONEY_INVOICES_FIELD_ISSUED; field <= MONEY_INVOICES_FIELD_PRINTED_PAID; field++) {
        if (given(event, field)) correct_number(record, event, field);
    }
}

static uint16_t correct_texts(money_invoices_slice *slice, money_invoices_record *record, const invoices_corrected *event,
                              ev_bytes tail) {
    money_invoices_cursor cursor = {.bytes = tail.bytes, .left = tail.len};
    ev_bytes supplier = money_invoices_take(&cursor, event->supplier_len);
    ev_bytes number = money_invoices_take(&cursor, event->number_len);
    ev_bytes vat_no = money_invoices_take(&cursor, event->vat_no_len);
    uint16_t refused = 0;
    if (given(event, INVOICES_FIELD_SUPPLIER)) {
        refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_SUPPLIER, supplier);
    }
    if (given(event, INVOICES_FIELD_NUMBER)) refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_NUMBER, number);
    if (given(event, INVOICES_FIELD_VAT_NO)) refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_VAT_NO, vat_no);
    return refused;
}

static uint16_t correct_code(money_invoices_slice *slice, money_invoices_record *record, const invoices_corrected *event,
                             const money_invoices_given_code *code) {
    if (!given(event, code->field)) return 0;
    return money_invoices_store_code(slice, record, code);
}

static uint16_t correct_codes(money_invoices_slice *slice, money_invoices_record *record, const invoices_corrected *event) {
    money_invoices_given_code eik = {.field = INVOICES_FIELD_EIK, .length = event->eik_len, .text = event->eik};
    money_invoices_given_code bic = {.field = INVOICES_FIELD_BIC, .length = event->bic_len, .text = event->bic};
    money_invoices_given_code iban = {.field = INVOICES_FIELD_IBAN, .length = event->iban_len, .text = event->iban};
    uint16_t refused = correct_code(slice, record, event, &eik);
    refused |= correct_code(slice, record, event, &bic);
    refused |= correct_code(slice, record, event, &iban);
    return refused;
}

static uint16_t given_scope(const invoices_corrected *event) {
    uint16_t scope = 0;
    if (given(event, INVOICES_FIELD_SUPPLIER)) scope |= MONEY_INVOICES_MISSING_SUPPLIER;
    if (given(event, INVOICES_FIELD_NUMBER)) scope |= MONEY_INVOICES_MISSING_NUMBER;
    if (given(event, INVOICES_FIELD_VAT_NO)) scope |= MONEY_INVOICES_MISSING_VAT_NO;
    if (given(event, INVOICES_FIELD_IBAN)) scope |= MONEY_INVOICES_MISSING_IBAN;
    return scope;
}

static void person_layer(money_invoices_record *record, const ev_head *head, const invoices_corrected *event) {
    record->corrected = (uint16_t)(record->corrected | event->fields);
    record->review = (uint16_t)(record->review & ~event->fields);
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->decided_by = event->person;
    record->decided_utc = money_invoices_seconds_of(head->time_us);
    if (record->kind == 0 && !given(event, MONEY_INVOICES_FIELD_KIND)) record->kind = INVOICES_KIND_INVOICE;
}

void money_invoices_slice_on_corrected(money_invoices_slice *slice, const ev_head *head, const invoices_corrected *event,
                                       ev_bytes tail) {
    money_invoices_record *record = money_invoices_record_at(slice, event->invoice);
    uint16_t missing;
    if (record == NULL || !correction_fits(event, tail)) {
        money_invoices_count_rejected(slice);
        return;
    }
    correct_numbers(record, event);
    missing = money_invoices_given_missing(event->text_missing);
    missing |= correct_texts(slice, record, event, tail);
    missing |= correct_codes(slice, record, event);
    money_invoices_set_missing(record, given_scope(event), missing);
    person_layer(record, head, event);
}
