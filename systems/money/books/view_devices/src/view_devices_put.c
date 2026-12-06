#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

const books_labels_keys view_devices_label_keys = {.label = VIEW_DEVICES_KEY_LABEL, .number = VIEW_DEVICES_KEY_NUMBER};

enum { TENS = 10, HUNDRED = 100, FIGURE_COUNT = 5 };

static const char *const register_titles[] = {"Other", "Door", "Bar", "Other"};
static const char *const payment_figures[FIGURE_COUNT] = {"cash", "card", "other", "total", "storno"};
static const char *const vat_figures[FIGURE_COUNT] = {"group_a", "group_b", "group_v", "group_g", "vat"};

int64_t view_devices_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

uint8_t view_devices_held_length(uint8_t length, uint8_t most) {
    return length < most ? length : most;
}

void view_devices_put_rate(rows *builder, uint16_t rate) {
    books_labels_put_rate(builder, VIEW_DEVICES_KEY_NUMBER, rate);
}

void view_devices_put_label(rows *builder, const fiscal_book *book, uint8_t device) {
    books_labels_put_device(builder, view_devices_label_keys, fiscal_device_label(book, device), device);
}

const char *view_devices_vendor_word(uint8_t vendor) {
    return books_labels_vendor_word(vendor);
}

const char *view_devices_register_word(uint8_t register_kind) {
    return books_labels_register_word(register_kind);
}

const char *view_devices_register_title(uint8_t register_kind) {
    return register_kind < sizeof register_titles / sizeof register_titles[0] ? register_titles[register_kind] : "Other";
}

const char *view_devices_kind_word(uint8_t kind) {
    return books_labels_kind_word(kind);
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
