#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

enum { EIK_SHORT = 9, EIK_LONG = 13, BIC_SHORT = 8, BIC_LONG = 11, BIC_BANK_LETTERS = 4, IBAN_HEAD = 4 };

static bool is_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static bool is_upper(char letter) {
    return letter >= 'A' && letter <= 'Z';
}

static bool upper_or_digit(const char *text, size_t from, size_t length) {
    for (size_t position = from; position < length; position++) {
        if (!is_upper(text[position]) && !is_digit(text[position])) return false;
    }
    return true;
}

static bool eik_shape(const char *text, size_t length) {
    if (length != EIK_SHORT && length != EIK_LONG) return false;
    for (size_t position = 0; position < length; position++) {
        if (!is_digit(text[position])) return false;
    }
    return true;
}

static bool iban_shape(const char *text, size_t length) {
    if (length < MONEY_INVOICES_IBAN_MIN || length > INVOICES_IBAN_MAX) return false;
    return is_upper(text[0]) && is_upper(text[1]) && is_digit(text[2]) && is_digit(text[3]) &&
           upper_or_digit(text, IBAN_HEAD, length);
}

static bool bic_shape(const char *text, size_t length) {
    if (length != BIC_SHORT && length != BIC_LONG) return false;
    for (size_t position = 0; position < BIC_BANK_LETTERS; position++) {
        if (!is_upper(text[position])) return false;
    }
    return upper_or_digit(text, BIC_BANK_LETTERS, length);
}

bool money_invoices_code_shape(uint8_t field, const char *text, size_t length) {
    switch (field) {
    case INVOICES_FIELD_EIK: return eik_shape(text, length);
    case INVOICES_FIELD_IBAN: return iban_shape(text, length);
    case INVOICES_FIELD_BIC: return bic_shape(text, length);
    default: return false;
    }
}

static uint32_t iban_find(const money_invoices_slice *slice, const char *text, size_t length) {
    uint32_t held = slice->n_ibans < MONEY_INVOICES_IBANS_CAP ? slice->n_ibans : MONEY_INVOICES_IBANS_CAP;
    for (uint32_t entry = 0; entry < held; entry++) {
        const money_invoices_iban *known = &slice->ibans[entry];
        if (known->length == length && memcmp(known->iban, text, length) == 0) return entry + 1u;
    }
    return 0;
}

static bool store_iban(money_invoices_slice *slice, money_invoices_record *record, const money_invoices_given_code *code) {
    uint32_t entry = iban_find(slice, code->text, code->length);
    if (entry == 0) {
        money_invoices_iban *made;
        if (slice->n_ibans >= MONEY_INVOICES_IBANS_CAP) return false;
        made = &slice->ibans[slice->n_ibans];
        memset(made, 0, sizeof *made);
        memcpy(made->iban, code->text, code->length);
        made->length = code->length;
        slice->n_ibans++;
        entry = slice->n_ibans;
    }
    record->iban = (uint16_t)entry;
    return true;
}

static void clear_code(money_invoices_record *record, uint8_t field) {
    if (field == INVOICES_FIELD_EIK) memset(record->eik, 0, sizeof record->eik);
    if (field == INVOICES_FIELD_BIC) memset(record->bic, 0, sizeof record->bic);
    if (field == INVOICES_FIELD_IBAN) record->iban = 0;
}

static bool keep_code(money_invoices_slice *slice, money_invoices_record *record, const money_invoices_given_code *code) {
    if (code->field == INVOICES_FIELD_IBAN) return store_iban(slice, record, code);
    if (code->field == INVOICES_FIELD_EIK) memcpy(record->eik, code->text, code->length);
    if (code->field == INVOICES_FIELD_BIC) memcpy(record->bic, code->text, code->length);
    return true;
}

uint16_t money_invoices_store_code(money_invoices_slice *slice, money_invoices_record *record,
                                   const money_invoices_given_code *code) {
    uint16_t missing = code->field == INVOICES_FIELD_IBAN ? MONEY_INVOICES_MISSING_IBAN : 0;
    clear_code(record, code->field);
    if (code->length == 0) return 0;
    if (!money_invoices_code_shape(code->field, code->text, code->length) || !keep_code(slice, record, code)) {
        money_invoices_count_rejected(slice);
        return missing;
    }
    return 0;
}

static size_t bounded(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return end == NULL ? capacity : (size_t)(end - field);
}

core_str_t money_invoices_stored_code(const money_invoices_slice *slice, const money_invoices_record *record,
                                      uint8_t field) {
    core_str_t code = {NULL, 0};
    if (field == INVOICES_FIELD_EIK) code = (core_str_t){record->eik, bounded(record->eik, sizeof record->eik)};
    if (field == INVOICES_FIELD_BIC) code = (core_str_t){record->bic, bounded(record->bic, sizeof record->bic)};
    if (field == INVOICES_FIELD_IBAN && record->iban != 0 && record->iban <= slice->n_ibans &&
        record->iban <= MONEY_INVOICES_IBANS_CAP) {
        const money_invoices_iban *entry = &slice->ibans[record->iban - 1u];
        code = (core_str_t){entry->iban, entry->length <= sizeof entry->iban ? entry->length : sizeof entry->iban};
    }
    return code.len == 0 ? (core_str_t){NULL, 0} : code;
}
