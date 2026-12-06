#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static void view_devices_put_code(rows *builder, const char *bytes, uint8_t length, uint8_t most) {
    rows_text(builder, VIEW_DEVICES_KEY_SERIAL, (core_str_t){bytes, view_devices_held_length(length, most)});
}

static void view_devices_put_mirror(rows *builder, const books_fiscal_device_set *record) {
    if (record->mirror != BOOKS_MIRROR_POS) {
        rows_literal(builder, "not mirrored");
        return;
    }
    rows_literal(builder, "pos ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, record->pos_register);
}

static void view_devices_put_memory(rows *builder, const books_fiscal_device_set *record) {
    if (record->memory_len == 0u) {
        rows_literal(builder, "none");
        return;
    }
    view_devices_put_code(builder, record->memory, record->memory_len, BOOKS_MEMORY_MAX);
}

static void view_devices_put_span(rows *builder, const books_fiscal_device_set *record) {
    rows_literal(builder, " | in use ");
    words_put_date(builder, VIEW_DEVICES_KEY_DATE, record->from_day);
    rows_literal(builder, " to ");
    if (record->to_day == 0) {
        rows_literal(builder, "now");
    } else {
        words_put_date(builder, VIEW_DEVICES_KEY_DATE, record->to_day);
    }
}

void view_devices_put_device_line(rows *builder, const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    if (record == NULL) return;
    rows_literal(builder, "Device ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, device);
    rows_literal(builder, " ");
    view_devices_put_label(builder, book, device);
    rows_literal(builder, " | ");
    rows_literal(builder, view_devices_vendor_word(record->vendor));
    rows_literal(builder, " | ");
    rows_literal(builder, view_devices_register_word(record->register_kind));
    rows_literal(builder, " | ");
    view_devices_put_mirror(builder, record);
    rows_literal(builder, " | serial ");
    view_devices_put_code(builder, record->serial, record->serial_len, BOOKS_SERIAL_MAX);
    rows_literal(builder, " | memory ");
    view_devices_put_memory(builder, record);
    view_devices_put_span(builder, record);
}

static unsigned view_devices_review_count(uint8_t review) {
    unsigned count = 0;
    for (unsigned bit = 0; bit < VIEW_DEVICES_REVIEW_BITS; bit++) count += (review >> bit) & 1u;
    return count;
}

static books_labels_report view_devices_report_of(const books_fiscal_report_set *report) {
    books_labels_report shown = {.file = report->file, .first_z = report->first_z, .last_z = report->last_z,
                                 .z_count = report->z_count, .zsum = report->source == BOOKS_REPORT_ZSUM,
                                 .checked = (report->flags & BOOKS_REPORT_CHECKED) != 0u,
                                 .lev = report->currency == VIEW_DEVICES_CURRENCY_BGN};
    shown.to_check = view_devices_review_count(report->review);
    return shown;
}

static void view_devices_put_held(rows *builder, const view_devices_inputs *reads, fiscal_key key) {
    const books_fiscal_report_set *found[BOOKS_LABELS_HELD_MAX];
    books_labels_report reports[BOOKS_LABELS_HELD_MAX];
    books_labels_held held = {.reports = reports, .kind = key.kind};
    held.count = fiscal_reports_held(reads->fiscal, &key, found, BOOKS_LABELS_HELD_MAX);
    for (size_t index = 0; index < held.count; index++) reports[index] = view_devices_report_of(found[index]);
    held.waived = held.count == 0u && monthend_fiscal_waived(reads->months, key.month_day, key.device, key.kind);
    books_labels_put_held(builder, view_devices_label_keys, &held);
}

void view_devices_put_both_held(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    fiscal_key key = {.month_day = month, .device = device, .kind = BOOKS_REPORT_PAYMENTS};
    view_devices_put_held(builder, reads, key);
    rows_literal(builder, ", ");
    key.kind = BOOKS_REPORT_VAT;
    view_devices_put_held(builder, reads, key);
}
