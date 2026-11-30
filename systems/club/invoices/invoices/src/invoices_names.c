#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

enum { ASCII_CASE_GAP = 'a' - 'A' };

typedef struct {
    uint16_t number;
    const char *code;
} currency_row_t;

static const char *const field_names[] = {
    NULL,           "supplier_name", "supplier_eik",   "supplier_vat_number", "iban",           "bic",
    "invoice_number", "issue_date",  "tax_event_date", "due_date",            "net",            "vat",
    "gross",        "currency",      "payment_method", "document_kind",       "paid_on_document", "path",
    "drive_file_id", "reader_note",  "note",
};

static const char *const state_names[] = {NULL, "new", "read", "unreadable", "not_an_invoice", "skipped"};

static const char *const kind_names[] = {NULL, "invoice", "credit_note", "debit_note", "proforma"};

static const char *const method_names[] = {NULL, "bank_transfer", "card", "cash", "other"};

static const char *const mime_names[] = {NULL, "pdf", "image", "sheet", "document", "other"};

static const char *const sheet_types[] = {
    "application/vnd.ms-excel",
    "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet",
    "application/vnd.oasis.opendocument.spreadsheet",
    "text/csv",
};

static const char *const document_types[] = {
    "application/msword",
    "application/vnd.openxmlformats-officedocument.wordprocessingml.document",
    "application/vnd.oasis.opendocument.text",
    "text/plain",
};

static const currency_row_t currency_rows[] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

_Static_assert(sizeof field_names / sizeof field_names[0] == INVOICES_FIELDS_ALL + 1, "a name for every field");

static core_str_t no_name(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

static core_str_t name_at(const char *const *names, size_t count, size_t index) {
    if (index == 0 || index >= count) return no_name();
    return core_str_from_cstr(names[index]);
}

static bool index_of(const char *const *names, size_t count, core_str_t name, uint8_t *index) {
    size_t position;
    if (index == NULL || name.ptr == NULL) return false;
    for (position = 1; position < count; position++) {
        if (core_str_eq(name, core_str_from_cstr(names[position]))) {
            *index = (uint8_t)position;
            return true;
        }
    }
    return false;
}

core_str_t invoices_field_name(uint8_t field) {
    return name_at(field_names, sizeof field_names / sizeof field_names[0], field);
}

bool invoices_field_from_name(core_str_t name, uint8_t *field) {
    return index_of(field_names, sizeof field_names / sizeof field_names[0], name, field);
}

core_str_t invoices_state_name(uint8_t state) {
    return name_at(state_names, sizeof state_names / sizeof state_names[0], state);
}

core_str_t invoices_kind_name(uint8_t kind) {
    return name_at(kind_names, sizeof kind_names / sizeof kind_names[0], kind);
}

bool invoices_kind_from_name(core_str_t name, uint8_t *kind) {
    return index_of(kind_names, sizeof kind_names / sizeof kind_names[0], name, kind);
}

core_str_t invoices_method_name(uint8_t method) {
    return name_at(method_names, sizeof method_names / sizeof method_names[0], method);
}

bool invoices_method_from_name(core_str_t name, uint8_t *method) {
    return index_of(method_names, sizeof method_names / sizeof method_names[0], name, method);
}

core_str_t invoices_mime_name(uint8_t mime) {
    return name_at(mime_names, sizeof mime_names / sizeof mime_names[0], mime);
}

static char lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + ASCII_CASE_GAP) : letter;
}

static bool same_folded(core_str_t text, const char *expected, size_t expected_len) {
    size_t position;
    if (text.len != expected_len) return false;
    for (position = 0; position < expected_len; position++) {
        if (lower(text.ptr[position]) != expected[position]) return false;
    }
    return true;
}

static bool among(core_str_t text, const char *const *types, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (same_folded(text, types[position], strlen(types[position]))) return true;
    }
    return false;
}

static core_str_t bare_type(core_str_t mime_type) {
    core_str_t bare = mime_type;
    const char *stop = memchr(mime_type.ptr, ';', mime_type.len);
    if (stop != NULL) bare.len = (size_t)(stop - mime_type.ptr);
    return core_str_trim(bare);
}

uint8_t invoices_mime_from_type(core_str_t mime_type) {
    static const char image_lead[] = "image/";
    core_str_t bare;
    core_str_t lead;
    if (mime_type.ptr == NULL || mime_type.len == 0) return INVOICES_MIME_OTHER;
    bare = bare_type(mime_type);
    if (same_folded(bare, "application/pdf", strlen("application/pdf"))) return INVOICES_MIME_PDF;
    lead.ptr = bare.ptr;
    lead.len = bare.len < sizeof image_lead - 1u ? bare.len : sizeof image_lead - 1u;
    if (bare.len > lead.len && same_folded(lead, image_lead, sizeof image_lead - 1u)) return INVOICES_MIME_IMAGE;
    if (among(bare, sheet_types, sizeof sheet_types / sizeof sheet_types[0])) return INVOICES_MIME_SHEET;
    if (among(bare, document_types, sizeof document_types / sizeof document_types[0])) return INVOICES_MIME_DOCUMENT;
    return INVOICES_MIME_OTHER;
}

core_str_t invoices_currency_code(uint16_t currency) {
    size_t row;
    for (row = 0; row < sizeof currency_rows / sizeof currency_rows[0]; row++) {
        if (currency_rows[row].number == currency) return core_str_from_cstr(currency_rows[row].code);
    }
    return no_name();
}

bool invoices_currency_from_code(core_str_t code, uint16_t *currency) {
    size_t row;
    if (currency == NULL || code.ptr == NULL) return false;
    for (row = 0; row < sizeof currency_rows / sizeof currency_rows[0]; row++) {
        if (core_str_eq(code, core_str_from_cstr(currency_rows[row].code))) {
            *currency = currency_rows[row].number;
            return true;
        }
    }
    return false;
}
