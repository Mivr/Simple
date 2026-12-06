#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_devices/src/view_devices_glue.h"

enum { MONTH_TEXT_BYTES = 8, TENS = 10, HUNDRED = 100, FIGURE_COUNT = 5 };

static const char *const vendors[] = {"other", "datecs", "daisy", "other"};
static const char *const registers[] = {"other", "door", "bar", "other"};
static const char *const register_titles[] = {"Other", "Door", "Bar", "Other"};
static const char *const payment_figures[FIGURE_COUNT] = {"cash", "card", "other", "total", "storno"};
static const char *const vat_figures[FIGURE_COUNT] = {"group_a", "group_b", "group_v", "group_g", "vat"};

int32_t view_devices_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_DEVICES_LAST_DAY ? VIEW_DEVICES_LAST_DAY : (int32_t)day;
}

int64_t view_devices_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

uint8_t view_devices_held_length(uint8_t length, uint8_t most) {
    return length < most ? length : most;
}

void view_devices_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_devices_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_DEVICES_KEY_DATE, (core_str_t){shown, length});
}

void view_devices_put_month(rows *builder, int64_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(view_devices_clamped_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_DEVICES_KEY_DATE, (core_str_t){shown, length});
}

void view_devices_put_amount(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, cents);
}

void view_devices_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, value);
}

void view_devices_put_rate(rows *builder, uint16_t rate) {
    char decimals[3] = {(char)('0' + (rate % HUNDRED) / TENS), (char)('0' + rate % TENS), 0};
    view_devices_put_number(builder, rate / HUNDRED);
    rows_literal(builder, ".");
    rows_literal(builder, decimals);
}

void view_devices_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    view_devices_put_number(builder, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void view_devices_put_label(rows *builder, const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    uint8_t length = record == NULL ? 0u : view_devices_held_length(record->label_len, BOOKS_DEVICE_LABEL_MAX);
    if (length == 0u) {
        rows_literal(builder, "device ");
        view_devices_put_number(builder, device);
        return;
    }
    rows_text(builder, VIEW_DEVICES_KEY_LABEL, (core_str_t){record->label, length});
}

const char *view_devices_vendor_word(uint8_t vendor) {
    return vendor < sizeof vendors / sizeof vendors[0] ? vendors[vendor] : "other";
}

const char *view_devices_register_word(uint8_t register_kind) {
    return register_kind < sizeof registers / sizeof registers[0] ? registers[register_kind] : "other";
}

const char *view_devices_register_title(uint8_t register_kind) {
    return register_kind < sizeof register_titles / sizeof register_titles[0] ? register_titles[register_kind] : "Other";
}

const char *view_devices_kind_word(uint8_t kind) {
    return kind == BOOKS_REPORT_VAT ? "vat" : "payments";
}

const char *view_devices_source_word(uint8_t source) {
    return source == BOOKS_REPORT_ZSUM ? "Z sum" : "printed";
}

const char *view_devices_figure_word(uint8_t kind, uint8_t index) {
    if (index >= FIGURE_COUNT) return "figure";
    return kind == BOOKS_REPORT_VAT ? vat_figures[index] : payment_figures[index];
}

void view_devices_problem(view_devices_problems *problems, const char *first, const char *later) {
    rows_literal(problems->builder, problems->any ? later : first);
    problems->any = true;
}
