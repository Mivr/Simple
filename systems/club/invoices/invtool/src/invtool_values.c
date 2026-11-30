#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef enum {
    VALUE_WORD,
    VALUE_CODE,
    VALUE_DATE,
    VALUE_AMOUNT,
    VALUE_CURRENCY,
    VALUE_METHOD,
    VALUE_KIND,
    VALUE_FLAG
} value_kind_t;

static value_kind_t kind_of(uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER:
    case INVOICES_FIELD_NUMBER: return VALUE_WORD;
    case INVOICES_FIELD_EIK:
    case INVOICES_FIELD_VAT_NO:
    case INVOICES_FIELD_IBAN:
    case INVOICES_FIELD_BIC: return VALUE_CODE;
    case INVOICES_FIELD_ISSUED:
    case INVOICES_FIELD_TAX_EVENT:
    case INVOICES_FIELD_DUE: return VALUE_DATE;
    case INVOICES_FIELD_NET:
    case INVOICES_FIELD_VAT:
    case INVOICES_FIELD_GROSS: return VALUE_AMOUNT;
    case INVOICES_FIELD_CURRENCY: return VALUE_CURRENCY;
    case INVOICES_FIELD_METHOD: return VALUE_METHOD;
    case INVOICES_FIELD_KIND: return VALUE_KIND;
    default: return VALUE_FLAG;
    }
}

static size_t word_max(uint8_t field) {
    return field == INVOICES_FIELD_SUPPLIER ? INVOICES_SUPPLIER_MAX : INVOICES_NUMBER_MAX;
}

static bool word_parse(const json_value_t *value, uint8_t field, invtool_purpose_t purpose,
                       invtool_values_t *values) {
    core_str_t word;
    if (!json_get_str(value, &word) || word.len > word_max(field) || !invtool_text_ok(word)) return false;
    if (word.len == 0 && purpose == INVTOOL_FOR_READING) return false;
    values->words[field - 1u] = word;
    return true;
}

static int32_t *day_slot(invoices_reading_t *reading, uint8_t field) {
    if (field == INVOICES_FIELD_ISSUED) return &reading->issued_day;
    return field == INVOICES_FIELD_TAX_EVENT ? &reading->tax_day : &reading->due_day;
}

static int32_t *cents_slot(invoices_reading_t *reading, uint8_t field) {
    if (field == INVOICES_FIELD_NET) return &reading->net_cents;
    return field == INVOICES_FIELD_VAT ? &reading->vat_cents : &reading->gross_cents;
}

static bool named_parse(const json_value_t *value, value_kind_t kind, invoices_reading_t *reading) {
    core_str_t name;
    if (!json_get_str(value, &name)) return false;
    if (kind == VALUE_CURRENCY) return invoices_currency_from_code(name, &reading->currency);
    if (kind == VALUE_METHOD) return invoices_method_from_name(name, &reading->method);
    return invoices_kind_from_name(name, &reading->kind);
}

static bool flag_parse(const json_value_t *value, invoices_reading_t *reading) {
    bool paid = false;
    if (!json_get_bool(value, &paid)) return false;
    if (paid) reading->flags |= INVOICES_FLAG_PRINTED_PAID;
    return true;
}

bool invtool_value_parse(const json_value_t *value, uint8_t field, invtool_purpose_t purpose,
                         invtool_values_t *values) {
    bool clearing = purpose == INVTOOL_FOR_CORRECTION;
    switch (kind_of(field)) {
    case VALUE_WORD: return word_parse(value, field, purpose, values);
    case VALUE_DATE: return invtool_day_of(value, clearing, day_slot(&values->reading, field));
    case VALUE_AMOUNT: return invtool_cents_of(value, cents_slot(&values->reading, field));
    case VALUE_FLAG: return flag_parse(value, &values->reading);
    case VALUE_CODE: return invtool_code_parse(value, field, purpose, values);
    default: return named_parse(value, kind_of(field), &values->reading);
    }
}

static void put_word_error(core_buf_t *text, uint8_t field) {
    invtool_put(text, ": give 1 to ");
    invtool_put_u64(text, word_max(field));
    invtool_put(text, " bytes of text without line breaks.");
}

static void put_named_error(core_buf_t *text, value_kind_t kind) {
    if (kind == VALUE_CURRENCY) {
        invtool_put(text, ": give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.");
    } else if (kind == VALUE_METHOD) {
        invtool_put(text, ": give bank_transfer, card, cash or other.");
    } else {
        invtool_put(text, ": give invoice, credit_note, debit_note or proforma.");
    }
}

static bool put_value_error(core_buf_t *text, uint8_t field) {
    value_kind_t kind = kind_of(field);
    if (kind == VALUE_DATE) return invtool_bad_date(text, invoices_field_name(field));
    invtool_put_str(text, invoices_field_name(field));
    if (kind == VALUE_WORD) {
        put_word_error(text, field);
    } else if (kind == VALUE_CODE) {
        invtool_put_code_error(text, field);
    } else if (kind == VALUE_AMOUNT) {
        invtool_put(text, ": give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.");
    } else if (kind == VALUE_FLAG) {
        invtool_put(text, ": give true or false.");
    } else {
        put_named_error(text, kind);
    }
    return invtool_fail(text, "");
}

static bool field_parse(const json_value_t *args, uint8_t field, invtool_purpose_t purpose, bool read_outcome,
                        invtool_values_t *values, core_buf_t *text) {
    core_str_t name = invoices_field_name(field);
    const json_value_t *value = json_obj_get(args, name);
    if (value == NULL) return true;
    if (!read_outcome) {
        invtool_put_str(text, name);
        return invtool_fail(text, ": give reading fields only with outcome read.");
    }
    if (!invtool_value_parse(value, field, purpose, values)) return put_value_error(text, field);
    values->given |= (uint16_t)(1u << (field - 1u));
    return true;
}

bool invtool_values_parse(const json_value_t *args, invtool_purpose_t purpose, bool read_outcome,
                          invtool_values_t *values, core_buf_t *text) {
    uint8_t field;
    memset(values, 0, sizeof *values);
    for (field = 1; field <= INVOICES_FIELDS; field++) {
        if (!field_parse(args, field, purpose, read_outcome, values, text)) return false;
    }
    return true;
}
