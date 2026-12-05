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
    view_devices_put_number(builder, record->pos_register);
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
    view_devices_put_date(builder, record->from_day);
    rows_literal(builder, " to ");
    if (record->to_day == 0) {
        rows_literal(builder, "now");
    } else {
        view_devices_put_date(builder, record->to_day);
    }
}

void view_devices_put_device_line(rows *builder, const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    if (record == NULL) return;
    rows_literal(builder, "Device ");
    view_devices_put_number(builder, device);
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

static void view_devices_put_printed(rows *builder, const books_fiscal_report_set *report) {
    bool checked = (report->flags & BOOKS_REPORT_CHECKED) != 0u;
    rows_literal(builder, "printed (");
    if (report->file == 0u) {
        rows_literal(builder, "journal");
    } else {
        rows_literal(builder, "file ");
        view_devices_put_number(builder, report->file);
    }
    if (checked) rows_literal(builder, ", checked");
    if (!checked && report->review != 0u) {
        rows_literal(builder, ", ");
        view_devices_put_count(builder, view_devices_review_count(report->review), "figure to check", "figures to check");
    }
    rows_literal(builder, ")");
}

static void view_devices_put_zsum(rows *builder, const books_fiscal_report_set *report) {
    if (report->z_count == 0u) {
        rows_literal(builder, "Z sum, no Z reports");
        return;
    }
    rows_literal(builder, "Z sum Z ");
    view_devices_put_number(builder, report->first_z);
    rows_literal(builder, "-");
    view_devices_put_number(builder, report->last_z);
    rows_literal(builder, " (");
    view_devices_put_number(builder, report->z_count);
    rows_literal(builder, ")");
}

static bool view_devices_put_source(rows *builder, const fiscal_book *book, fiscal_key key, bool joined) {
    static const uint16_t currencies[] = {VIEW_DEVICES_CURRENCY_EUR, VIEW_DEVICES_CURRENCY_BGN};
    for (size_t index = 0; index < sizeof currencies / sizeof currencies[0]; index++) {
        const books_fiscal_report_set *report = NULL;
        key.currency = currencies[index];
        report = fiscal_report(book, &key);
        if (report == NULL) continue;
        if (joined) rows_literal(builder, " and ");
        joined = true;
        if (key.source == BOOKS_REPORT_PRINTED) view_devices_put_printed(builder, report);
        if (key.source == BOOKS_REPORT_ZSUM) view_devices_put_zsum(builder, report);
        if (report->currency == VIEW_DEVICES_CURRENCY_BGN) rows_literal(builder, " in BGN");
    }
    return joined;
}

static bool view_devices_waived(const monthend_months *months, int32_t month, uint8_t subject, uint8_t report) {
    books_monthend_marked key = {.month_day = month, .item = BOOKS_ITEM_FISCAL, .subject = subject, .report = report};
    const monthend_mark_row *mark = monthend_mark_of(months, &key);
    return mark != NULL && mark->action == BOOKS_MARK_WAIVE;
}

static bool view_devices_kind_waived(const monthend_months *months, uint8_t device, uint8_t kind, int32_t month) {
    return view_devices_waived(months, month, 0, BOOKS_REPORT_BOTH) ||
           view_devices_waived(months, month, device, BOOKS_REPORT_BOTH) || view_devices_waived(months, month, device, kind);
}

static void view_devices_put_held(rows *builder, const view_devices_inputs *reads, fiscal_key key) {
    uint8_t device = key.device;
    uint8_t kind = key.kind;
    int32_t month = key.month_day;
    bool held;
    key.source = BOOKS_REPORT_PRINTED;
    rows_literal(builder, view_devices_kind_word(kind));
    rows_literal(builder, " ");
    held = view_devices_put_source(builder, reads->fiscal, key, false);
    key.source = BOOKS_REPORT_ZSUM;
    held = view_devices_put_source(builder, reads->fiscal, key, held);
    if (held) return;
    rows_literal(builder, view_devices_kind_waived(reads->months, device, kind, month) ? "waived" : "missing");
}

void view_devices_put_both_held(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    fiscal_key key = {.month_day = month, .device = device, .kind = BOOKS_REPORT_PAYMENTS};
    view_devices_put_held(builder, reads, key);
    rows_literal(builder, ", ");
    key.kind = BOOKS_REPORT_VAT;
    view_devices_put_held(builder, reads, key);
}
