#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_glue.h"
#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

enum {
    READING_SCOPE = MONEY_INVOICES_MISSING_SUPPLIER | MONEY_INVOICES_MISSING_NUMBER | MONEY_INVOICES_MISSING_VAT_NO |
                    MONEY_INVOICES_MISSING_READER_NOTE | MONEY_INVOICES_MISSING_IBAN
};

static bool lengths_fit(const invoices_reading_set *event) {
    if (event->supplier_len > INVOICES_SUPPLIER_MAX || event->number_len > INVOICES_NUMBER_MAX) return false;
    if (event->vat_no_len > INVOICES_VAT_NO_MAX || event->note_len > INVOICES_NOTE_MAX) return false;
    return event->eik_len <= INVOICES_EIK_MAX && event->bic_len <= INVOICES_BIC_MAX && event->iban_len <= INVOICES_IBAN_MAX;
}

static bool reading_fits(const invoices_reading_set *event, ev_bytes tail) {
    uint32_t total = (uint32_t)event->supplier_len + event->number_len + event->vat_no_len + event->note_len;
    return lengths_fit(event) && tail.len == total;
}

static void copy_reading(money_invoices_record *record, const invoices_reading_set *event) {
    record->reader_state = event->outcome;
    record->issued_day = event->issued_day;
    record->tax_day = event->tax_day;
    record->due_day = event->due_day;
    record->net_cents = event->net_cents;
    record->vat_cents = event->vat_cents;
    record->gross_cents = event->gross_cents;
    record->currency = event->currency;
    record->kind = event->kind;
    record->method = event->method;
    record->flags = event->flags;
    record->review = event->review;
    memcpy(record->confidence, event->confidence, sizeof record->confidence);
}

uint16_t money_invoices_given_missing(uint8_t given) {
    static const uint16_t bits[5] = {MONEY_INVOICES_MISSING_SUPPLIER, MONEY_INVOICES_MISSING_NUMBER,
                                     MONEY_INVOICES_MISSING_VAT_NO, MONEY_INVOICES_MISSING_READER_NOTE,
                                     MONEY_INVOICES_MISSING_IBAN};
    uint16_t missing = 0;
    for (uint32_t index = 0; index < 5; index++) {
        if ((given & (1u << index)) != 0) missing |= bits[index];
    }
    return missing;
}

static uint16_t reading_texts(money_invoices_slice *slice, money_invoices_record *record,
                              const invoices_reading_set *event, ev_bytes tail) {
    money_invoices_cursor cursor = {.bytes = tail.bytes, .left = tail.len};
    uint16_t refused = 0;
    refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_SUPPLIER, money_invoices_take(&cursor, event->supplier_len));
    refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_NUMBER, money_invoices_take(&cursor, event->number_len));
    refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_VAT_NO, money_invoices_take(&cursor, event->vat_no_len));
    refused |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_READER_NOTE, money_invoices_take(&cursor, event->note_len));
    return refused;
}

static uint16_t reading_codes(money_invoices_slice *slice, money_invoices_record *record, const invoices_reading_set *event) {
    money_invoices_given_code eik = {.field = INVOICES_FIELD_EIK, .length = event->eik_len, .text = event->eik};
    money_invoices_given_code bic = {.field = INVOICES_FIELD_BIC, .length = event->bic_len, .text = event->bic};
    money_invoices_given_code iban = {.field = INVOICES_FIELD_IBAN, .length = event->iban_len, .text = event->iban};
    uint16_t refused = money_invoices_store_code(slice, record, &eik);
    refused |= money_invoices_store_code(slice, record, &bic);
    refused |= money_invoices_store_code(slice, record, &iban);
    return refused;
}

void money_invoices_slice_on_reading_set(money_invoices_slice *slice, const ev_head *head,
                                         const invoices_reading_set *event, ev_bytes tail) {
    money_invoices_record *record = money_invoices_record_at(slice, event->invoice);
    uint16_t missing;
    (void)head;
    if (record == NULL || !reading_fits(event, tail)) {
        money_invoices_count_rejected(slice);
        return;
    }
    copy_reading(record, event);
    missing = money_invoices_given_missing(event->text_missing);
    missing |= reading_texts(slice, record, event, tail);
    missing |= reading_codes(slice, record, event);
    money_invoices_set_missing(record, READING_SCOPE, missing);
}
