#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices_lines/invoices_lines.h"

typedef struct {
    uint16_t number;
    const char *code;
} invoices_lines_currency;

static const char *const invoices_lines_fields[INVOICES_LINES_FIELD_COUNT + 1] = {
    NULL,           "supplier_name", "supplier_eik",   "supplier_vat_number", "iban",           "bic",
    "invoice_number", "issue_date",  "tax_event_date", "due_date",            "net",            "vat",
    "gross",        "currency",      "payment_method", "document_kind",       "paid_on_document", "path",
    "drive_file_id", "reader_note",  "note",
};

static const char *const invoices_lines_kinds[] = {NULL, "invoice", "credit_note", "debit_note", "proforma"};
static const char *const invoices_lines_methods[] = {NULL, "bank_transfer", "card", "cash", "other"};
static const char *const invoices_lines_mimes[INVOICES_LINES_MIME_COUNT + 1] = {NULL, "pdf", "image", "sheet", "document", "other"};

static const invoices_lines_currency invoices_lines_currencies[INVOICES_LINES_CURRENCY_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

static core_str_t invoices_lines_named(const char *const *names, size_t count, size_t index) {
    if (index == 0 || index >= count) return (core_str_t){NULL, 0};
    return core_str_from_cstr(names[index]);
}

core_str_t invoices_lines_field_name(uint8_t field) {
    return invoices_lines_named(invoices_lines_fields, sizeof invoices_lines_fields / sizeof invoices_lines_fields[0], field);
}

core_str_t invoices_lines_method_name(uint8_t method) {
    return invoices_lines_named(invoices_lines_methods, sizeof invoices_lines_methods / sizeof invoices_lines_methods[0], method);
}

core_str_t invoices_lines_kind_name(uint8_t kind) {
    return invoices_lines_named(invoices_lines_kinds, sizeof invoices_lines_kinds / sizeof invoices_lines_kinds[0], kind);
}

core_str_t invoices_lines_mime_name(uint8_t mime) {
    return invoices_lines_named(invoices_lines_mimes, sizeof invoices_lines_mimes / sizeof invoices_lines_mimes[0], mime);
}

core_str_t invoices_lines_currency_code(uint16_t currency) {
    for (size_t row = 0; row < INVOICES_LINES_CURRENCY_ROWS; row++) {
        if (invoices_lines_currencies[row].number == currency) return core_str_from_cstr(invoices_lines_currencies[row].code);
    }
    return (core_str_t){NULL, 0};
}

uint16_t invoices_lines_missing_bit(uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER: return MONEY_INVOICES_MISSING_SUPPLIER;
    case INVOICES_FIELD_VAT_NO: return MONEY_INVOICES_MISSING_VAT_NO;
    case INVOICES_FIELD_NUMBER: return MONEY_INVOICES_MISSING_NUMBER;
    case INVOICES_FIELD_PATH: return MONEY_INVOICES_MISSING_PATH;
    case INVOICES_FIELD_DRIVE_ID: return MONEY_INVOICES_MISSING_DRIVE_ID;
    case INVOICES_FIELD_READER_NOTE: return MONEY_INVOICES_MISSING_READER_NOTE;
    case INVOICES_FIELD_PERSON_NOTE: return MONEY_INVOICES_MISSING_PERSON_NOTE;
    case INVOICES_FIELD_IBAN: return MONEY_INVOICES_MISSING_IBAN;
    default: return 0;
    }
}

uint32_t invoices_lines_incomplete_fields(uint16_t text_missing) {
    static const uint8_t fields[] = {INVOICES_FIELD_SUPPLIER,  INVOICES_FIELD_IBAN,        INVOICES_FIELD_VAT_NO,
                                     INVOICES_FIELD_NUMBER,    INVOICES_FIELD_PATH,        INVOICES_FIELD_DRIVE_ID,
                                     INVOICES_FIELD_READER_NOTE, INVOICES_FIELD_PERSON_NOTE};
    uint32_t incomplete = 0;
    for (size_t index = 0; index < sizeof fields; index++) {
        if ((text_missing & invoices_lines_missing_bit(fields[index])) != 0) incomplete |= 1u << (fields[index] - 1u);
    }
    return incomplete;
}

size_t invoices_lines_text_limit(uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER: return INVOICES_SUPPLIER_MAX;
    case INVOICES_FIELD_VAT_NO: return INVOICES_VAT_NO_MAX;
    case INVOICES_FIELD_NUMBER: return INVOICES_NUMBER_MAX;
    case INVOICES_FIELD_PATH: return INVOICES_PATH_MAX;
    case INVOICES_FIELD_DRIVE_ID: return INVOICES_DRIVE_ID_MAX;
    case INVOICES_FIELD_READER_NOTE:
    case INVOICES_FIELD_PERSON_NOTE: return INVOICES_NOTE_MAX;
    default: return 0;
    }
}
