#include <string.h>

#include "systems/club/books/closetool/src/closetool_export.h"

enum { EXTENSION_MAX = 8 };

void closetool_csv_start(closetool_csv_t *csv, core_buf_t *text, size_t offset) {
    memset(csv, 0, sizeof *csv);
    closetool_page_start(&csv->page, text, offset);
}

void closetool_csv_begin(closetool_csv_t *csv) {
    closetool_page_begin(&csv->page);
}

void closetool_csv_end(closetool_csv_t *csv) {
    csv->rows++;
    closetool_page_end(&csv->page);
}

static bool needs_quotes(core_str_t value) {
    size_t position;
    for (position = 0; position < value.len; position++) {
        char byte = value.ptr[position];
        if (byte == ';' || byte == '"' || byte == '\n' || byte == '\r') return true;
    }
    return false;
}

void closetool_csv_text(closetool_csv_t *csv, core_str_t value) {
    core_buf_t *text = csv->page.text;
    size_t position;
    if (!needs_quotes(value)) {
        core_buf_put_str(text, value);
        return;
    }
    core_buf_put_char(text, '"');
    for (position = 0; position < value.len; position++) {
        if (value.ptr[position] == '"') core_buf_put_char(text, '"');
        core_buf_put_char(text, value.ptr[position]);
    }
    core_buf_put_char(text, '"');
}

void closetool_csv_word(closetool_csv_t *csv, const char *value) {
    closetool_csv_text(csv, core_str_from_cstr(value));
}

void closetool_csv_amount(closetool_csv_t *csv, int64_t cents) {
    closetool_put_amount(csv->page.text, cents);
}

void closetool_csv_number(closetool_csv_t *csv, uint64_t value) {
    core_buf_put_u64(csv->page.text, value);
}

void closetool_csv_date(closetool_csv_t *csv, int32_t day) {
    if (day != 0) closetool_put_date(csv->page.text, day);
}

void closetool_csv_next(closetool_csv_t *csv) {
    core_buf_put_char(csv->page.text, ';');
}

core_str_t closetool_file_text(const closetool_run_t *run, uint32_t file, uint8_t field) {
    if (run->invoice_texts == NULL) return core_str_from_cstr("");
    return invoices_text(run->invoice_texts, file, field);
}

static char lower(char byte) {
    return byte >= 'A' && byte <= 'Z' ? (char)(byte - 'A' + 'a') : byte;
}

static bool alphanumeric(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
}

static bool extension_of(core_str_t path, core_str_t *out) {
    size_t position = path.len, dot;
    while (position > 0 && path.ptr[position - 1u] != '.' && path.ptr[position - 1u] != '/') position--;
    if (position == 0 || path.ptr[position - 1u] != '.' || position == path.len) return false;
    if (path.len - position > EXTENSION_MAX) return false;
    for (dot = position; dot < path.len; dot++) {
        if (!alphanumeric(path.ptr[dot])) return false;
    }
    out->ptr = path.ptr + position;
    out->len = path.len - position;
    return true;
}

static const char *mime_extension(uint8_t mime) {
    static const char *const extensions[] = {"bin", "pdf", "jpg", "xlsx", "docx", "bin"};
    return mime < sizeof extensions / sizeof extensions[0] ? extensions[mime] : "bin";
}

void closetool_put_extension(core_buf_t *text, const closetool_run_t *run, uint32_t file) {
    const invoices_record_t *record = run->invoices == NULL ? NULL : invoices_record(run->invoices, file);
    core_str_t extension;
    size_t position;
    if (!extension_of(closetool_file_text(run, file, INVOICES_FIELD_PATH), &extension)) {
        closetool_put(text, mime_extension(record == NULL ? 0 : record->mime));
        return;
    }
    for (position = 0; position < extension.len; position++) core_buf_put_char(text, lower(extension.ptr[position]));
}

static bool kept_in_number(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
           byte == '-';
}

void closetool_put_invoice_target(core_buf_t *text, const closetool_run_t *run, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    core_str_t number = closetool_file_text(run, invoice, INVOICES_FIELD_NUMBER);
    size_t position;
    closetool_put(text, "03-purchases/");
    closetool_put_date(text, record->issued_day);
    core_buf_put_char(text, '-');
    core_buf_put(text, record->eik, closetool_bounded(record->eik, sizeof record->eik));
    core_buf_put_char(text, '-');
    for (position = 0; position < number.len; position++) {
        if (kept_in_number(number.ptr[position])) core_buf_put_char(text, number.ptr[position]);
    }
    core_buf_put_char(text, '.');
    closetool_put_extension(text, run, invoice);
}
