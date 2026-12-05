#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

typedef struct {
    uint16_t number;
    const char *code;
} view_files_currency;

static const char *const view_files_fields[VIEW_FILES_FIELD_COUNT + 1] = {
    NULL,           "supplier_name", "supplier_eik",   "supplier_vat_number", "iban",           "bic",
    "invoice_number", "issue_date",  "tax_event_date", "due_date",            "net",            "vat",
    "gross",        "currency",      "payment_method", "document_kind",       "paid_on_document", "path",
    "drive_file_id", "reader_note",  "note",
};

static const char *const view_files_kinds[] = {NULL, "invoice", "credit_note", "debit_note", "proforma"};
static const char *const view_files_methods[] = {NULL, "bank_transfer", "card", "cash", "other"};
static const char *const view_files_mimes[VIEW_FILES_MIME_COUNT + 1] = {NULL, "pdf", "image", "sheet", "document", "other"};

static const view_files_currency view_files_currencies[VIEW_FILES_CURRENCY_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

static core_str_t view_files_named(const char *const *names, size_t count, size_t index) {
    if (index == 0 || index >= count) return (core_str_t){NULL, 0};
    return core_str_from_cstr(names[index]);
}

core_str_t view_files_field_name(uint8_t field) {
    return view_files_named(view_files_fields, sizeof view_files_fields / sizeof view_files_fields[0], field);
}

core_str_t view_files_method_name(uint8_t method) {
    return view_files_named(view_files_methods, sizeof view_files_methods / sizeof view_files_methods[0], method);
}

core_str_t view_files_kind_name(uint8_t kind) {
    return view_files_named(view_files_kinds, sizeof view_files_kinds / sizeof view_files_kinds[0], kind);
}

core_str_t view_files_mime_name(uint8_t mime) {
    return view_files_named(view_files_mimes, sizeof view_files_mimes / sizeof view_files_mimes[0], mime);
}

core_str_t view_files_currency_code(uint16_t currency) {
    for (size_t row = 0; row < VIEW_FILES_CURRENCY_ROWS; row++) {
        if (view_files_currencies[row].number == currency) return core_str_from_cstr(view_files_currencies[row].code);
    }
    return (core_str_t){NULL, 0};
}

uint16_t view_files_missing_bit(uint8_t field) {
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

uint32_t view_files_incomplete_fields(uint16_t text_missing) {
    static const uint8_t fields[] = {INVOICES_FIELD_SUPPLIER,  INVOICES_FIELD_IBAN,        INVOICES_FIELD_VAT_NO,
                                     INVOICES_FIELD_NUMBER,    INVOICES_FIELD_PATH,        INVOICES_FIELD_DRIVE_ID,
                                     INVOICES_FIELD_READER_NOTE, INVOICES_FIELD_PERSON_NOTE};
    uint32_t incomplete = 0;
    for (size_t index = 0; index < sizeof fields; index++) {
        if ((text_missing & view_files_missing_bit(fields[index])) != 0) incomplete |= 1u << (fields[index] - 1u);
    }
    return incomplete;
}

size_t view_files_text_limit(uint8_t field) {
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
