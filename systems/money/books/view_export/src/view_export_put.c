#include <string.h>

#include "systems/money/books/view_export/src/view_export_glue.h"

enum { VIEW_EXPORT_REVIEW_BITS = 8 };

const books_labels_keys view_export_label_keys = {.label = VIEW_EXPORT_KEY_LABEL, .number = VIEW_EXPORT_KEY_NUMBER,
                                                  .name = VIEW_EXPORT_KEY_NAME, .date = VIEW_EXPORT_KEY_DATE,
                                                  .note = VIEW_EXPORT_KEY_NOTE};

void view_export_put_account(rows *builder, const bankbook_book *book, uint32_t account) {
    core_str_t label;
    bankbook_account_label(book, account, &label);
    books_labels_put_account(builder, view_export_label_keys, label, account);
}

void view_export_put_device(rows *builder, const fiscal_book *book, uint8_t device) {
    books_labels_put_device(builder, view_export_label_keys, fiscal_device_label(book, device), device);
}

static bool view_export_alphanumeric(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
}

static core_str_t view_export_extension_of(core_str_t path) {
    size_t place = path.len;
    core_str_t none = {NULL, 0};
    while (place > 0u && path.ptr[place - 1u] != '.' && path.ptr[place - 1u] != '/') place--;
    if (place == 0u || path.ptr[place - 1u] != '.' || place == path.len) return none;
    if (path.len - place > VIEW_EXPORT_EXTENSION_MAX) return none;
    for (size_t index = place; index < path.len; index++) {
        if (!view_export_alphanumeric(path.ptr[index])) return none;
    }
    return (core_str_t){path.ptr + place, path.len - place};
}

static const char *view_export_mime_extension(uint8_t mime) {
    static const char *const extensions[] = {"bin", "pdf", "jpg", "xlsx", "docx", "bin"};
    return mime < sizeof extensions / sizeof extensions[0] ? extensions[mime] : "bin";
}

void view_export_put_extension(rows *builder, const view_export_inputs *reads, uint32_t file) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, file);
    core_str_t extension = view_export_extension_of(money_invoices_text_of(reads->invoices, file, INVOICES_FIELD_PATH));
    char lowered[VIEW_EXPORT_EXTENSION_MAX];
    if (extension.ptr == NULL) {
        rows_literal(builder, view_export_mime_extension(record == NULL ? 0u : record->mime));
        return;
    }
    for (size_t place = 0; place < extension.len; place++) {
        char byte = extension.ptr[place];
        lowered[place] = byte >= 'A' && byte <= 'Z' ? (char)(byte - 'A' + 'a') : byte;
    }
    rows_text(builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){lowered, extension.len});
}

core_str_t view_export_eik_of(const money_invoices_record *record) {
    const char *stop = memchr(record->eik, 0, sizeof record->eik);
    return (core_str_t){record->eik, stop == NULL ? sizeof record->eik : (size_t)(stop - record->eik)};
}

uint8_t view_export_class_of(const view_export_inputs *reads, const money_invoices_record *record) {
    return monthend_class_held(reads->months, view_export_eik_of(record));
}

static bool view_export_kept_in_number(char byte) {
    return view_export_alphanumeric(byte) || byte == '-';
}

static void view_export_put_kept(rows *builder, core_str_t number) {
    size_t start = 0;
    if (number.ptr == NULL) return;
    for (size_t place = 0; place <= number.len; place++) {
        if (place < number.len && view_export_kept_in_number(number.ptr[place])) continue;
        rows_text(builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){number.ptr + start, place - start});
        start = place + 1u;
    }
}

void view_export_put_target(rows *builder, const view_export_inputs *reads, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    rows_literal(builder, "03-purchases/");
    words_put_date(builder, VIEW_EXPORT_KEY_DATE, record->issued_day);
    rows_literal(builder, "-");
    rows_text(builder, VIEW_EXPORT_KEY_TEXT, view_export_eik_of(record));
    rows_literal(builder, "-");
    view_export_put_kept(builder, money_invoices_text_of(reads->invoices, invoice, INVOICES_FIELD_NUMBER));
    rows_literal(builder, ".");
    view_export_put_extension(builder, reads, invoice);
}

static uint32_t view_export_review_count(uint8_t review) {
    uint32_t count = 0;
    for (uint32_t bit = 0; bit < VIEW_EXPORT_REVIEW_BITS; bit++) count += (review >> bit) & 1u;
    return count;
}

static books_labels_report view_export_report_of(const books_fiscal_report_set *report) {
    books_labels_report shown = {.file = report->file, .first_z = report->first_z, .last_z = report->last_z,
                                 .z_count = report->z_count, .zsum = report->source == BOOKS_REPORT_ZSUM,
                                 .checked = (report->flags & BOOKS_REPORT_CHECKED) != 0u,
                                 .lev = report->currency == VIEW_EXPORT_CURRENCY_BGN};
    shown.to_check = view_export_review_count(report->review);
    return shown;
}

static void view_export_put_held(rows *builder, const view_export_inputs *reads, fiscal_key key) {
    const books_fiscal_report_set *found[BOOKS_LABELS_HELD_MAX];
    books_labels_report reports[BOOKS_LABELS_HELD_MAX];
    books_labels_held held = {.reports = reports, .kind = key.kind};
    held.count = fiscal_reports_held(reads->fiscal, &key, found, BOOKS_LABELS_HELD_MAX);
    for (size_t index = 0; index < held.count; index++) reports[index] = view_export_report_of(found[index]);
    held.waived = held.count == 0u && monthend_fiscal_waived(reads->months, key.month_day, key.device, key.kind);
    books_labels_put_held(builder, view_export_label_keys, &held);
}

void view_export_put_both_held(rows *builder, const view_export_inputs *reads, uint8_t device, int32_t month) {
    fiscal_key key = {.month_day = month, .device = device, .kind = BOOKS_REPORT_PAYMENTS};
    view_export_put_held(builder, reads, key);
    rows_literal(builder, ", ");
    key.kind = BOOKS_REPORT_VAT;
    view_export_put_held(builder, reads, key);
}
