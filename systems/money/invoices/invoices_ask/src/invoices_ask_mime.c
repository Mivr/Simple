#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum {
    INVOICES_ASK_MIME_IMAGE = 2,
    INVOICES_ASK_MIME_SHEET = 3,
    INVOICES_ASK_MIME_DOCUMENT = 4,
    INVOICES_ASK_CASE_GAP = 'a' - 'A'
};

static const char invoices_ask_pdf_type[] = "application/pdf";
static const char invoices_ask_image_lead[] = "image/";

static const char *const invoices_ask_sheet_types[] = {
    "application/vnd.ms-excel",
    "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet",
    "application/vnd.oasis.opendocument.spreadsheet",
    "text/csv",
};

static const char *const invoices_ask_document_types[] = {
    "application/msword",
    "application/vnd.openxmlformats-officedocument.wordprocessingml.document",
    "application/vnd.oasis.opendocument.text",
    "text/plain",
};

static char invoices_ask_lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + INVOICES_ASK_CASE_GAP) : letter;
}

static bool invoices_ask_same_folded(core_str_t text, const char *expected, size_t expected_len) {
    if (text.len != expected_len) return false;
    for (size_t position = 0; position < expected_len; position++) {
        if (invoices_ask_lower(text.ptr[position]) != expected[position]) return false;
    }
    return true;
}

static bool invoices_ask_among(core_str_t text, const char *const *types, size_t count) {
    for (size_t position = 0; position < count; position++) {
        if (invoices_ask_same_folded(text, types[position], strlen(types[position]))) return true;
    }
    return false;
}

static core_str_t invoices_ask_bare_type(core_str_t mime_type) {
    core_str_t bare = mime_type;
    const char *stop = memchr(mime_type.ptr, ';', mime_type.len);
    if (stop != NULL) bare.len = (size_t)(stop - mime_type.ptr);
    return core_str_trim(bare);
}

static bool invoices_ask_image(core_str_t bare) {
    size_t lead_len = sizeof invoices_ask_image_lead - 1u;
    core_str_t lead = {bare.ptr, bare.len < lead_len ? bare.len : lead_len};
    return bare.len > lead.len && invoices_ask_same_folded(lead, invoices_ask_image_lead, lead_len);
}

uint8_t invoices_ask_mime(core_str_t mime_type) {
    core_str_t bare = {NULL, 0};
    if (mime_type.ptr == NULL || mime_type.len == 0u) return INVOICES_MIME_OTHER;
    bare = invoices_ask_bare_type(mime_type);
    if (invoices_ask_same_folded(bare, invoices_ask_pdf_type, sizeof invoices_ask_pdf_type - 1u)) return INVOICES_MIME_PDF;
    if (invoices_ask_image(bare)) return INVOICES_ASK_MIME_IMAGE;
    if (invoices_ask_among(bare, invoices_ask_sheet_types, sizeof invoices_ask_sheet_types / sizeof invoices_ask_sheet_types[0])) {
        return INVOICES_ASK_MIME_SHEET;
    }
    if (invoices_ask_among(bare, invoices_ask_document_types,
                           sizeof invoices_ask_document_types / sizeof invoices_ask_document_types[0])) {
        return INVOICES_ASK_MIME_DOCUMENT;
    }
    return INVOICES_MIME_OTHER;
}
