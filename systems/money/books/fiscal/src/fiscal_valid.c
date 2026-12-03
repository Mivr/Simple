#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/fiscal/src/fiscal_glue.h"

bool fiscal_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

bool fiscal_month_ok(int32_t month_day) {
    if (month_day < BOOKS_DAY_MIN || month_day > BOOKS_DAY_MAX) return false;
    return eutime_month_first(month_day) == month_day;
}

int64_t fiscal_magnitude(int64_t cents) {
    if (cents > FISCAL_AMOUNT_MAX_CENTS || cents < -FISCAL_AMOUNT_MAX_CENTS) return FISCAL_AMOUNT_MAX_CENTS + 1;
    return cents < 0 ? -cents : cents;
}

int64_t fiscal_sum(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

int64_t fiscal_difference(int64_t left, int64_t right) {
    if (right > 0 && left < INT64_MIN + right) return INT64_MIN;
    if (right < 0 && left > INT64_MAX + right) return INT64_MAX;
    return left - right;
}

uint8_t fiscal_held_bit(uint8_t kind, uint8_t source) {
    unsigned kind_index = (unsigned)(kind - BOOKS_REPORT_PAYMENTS) & 1u;
    unsigned source_index = (unsigned)(source - BOOKS_REPORT_PRINTED) & 1u;
    return (uint8_t)(1u << (kind_index * FISCAL_SOURCES + source_index));
}

static bool upper_or_digit(char symbol) {
    return (symbol >= 'A' && symbol <= 'Z') || (symbol >= '0' && symbol <= '9');
}

static bool label_symbol(char symbol, size_t position) {
    if (symbol >= 'a' && symbol <= 'z') return true;
    return position > 0 && ((symbol >= '0' && symbol <= '9') || symbol == '-');
}

static bool code_ok(const char *text, size_t capacity, uint8_t length, size_t min_len) {
    if (length < min_len || length > capacity) return false;
    for (size_t position = 0; position < length; position++) {
        if (!upper_or_digit(text[position])) return false;
    }
    return fiscal_all_zero(text + length, capacity - length);
}

static bool label_ok(const char *text, size_t capacity, uint8_t length) {
    if (length < 1 || length > capacity) return false;
    for (size_t position = 0; position < length; position++) {
        if (!label_symbol(text[position], position)) return false;
    }
    return fiscal_all_zero(text + length, capacity - length);
}

static bool kinds_ok(const books_fiscal_device_set *device) {
    return device->register_kind >= BOOKS_REGISTER_DOOR && device->register_kind <= BOOKS_REGISTER_OTHER &&
           device->vendor >= BOOKS_VENDOR_DATECS && device->vendor <= BOOKS_VENDOR_OTHER &&
           device->mirror >= BOOKS_MIRROR_POS && device->mirror <= BOOKS_MIRROR_NONE;
}

static bool mirror_fits(const books_fiscal_device_set *device) {
    if (device->mirror == BOOKS_MIRROR_NONE) return device->pos_register == 0;
    return device->pos_register != 0 &&
           (device->register_kind == BOOKS_REGISTER_DOOR || device->register_kind == BOOKS_REGISTER_BAR);
}

static bool device_texts_ok(const books_fiscal_device_set *device) {
    return code_ok(device->serial, sizeof device->serial, device->serial_len, 1u) &&
           code_ok(device->memory, sizeof device->memory, device->memory_len, 0u) &&
           label_ok(device->label, sizeof device->label, device->label_len);
}

static bool device_days_ok(const books_fiscal_device_set *device) {
    if (device->from_day < BOOKS_DAY_MIN || device->from_day > BOOKS_DAY_MAX) return false;
    if (device->to_day == 0) return true;
    return device->to_day >= device->from_day && device->to_day <= BOOKS_DAY_MAX;
}

uint8_t fiscal_device_problem(const books_fiscal_device_set *device) {
    if (!kinds_ok(device) || !mirror_fits(device) || !device_texts_ok(device)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (!fiscal_all_zero(device->reserved, sizeof device->reserved)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (!device_days_ok(device)) return BOOKS_FISCAL_REJECT_BAD_DATE;
    return FISCAL_VALID;
}

static bool rates_fit_kind(const books_fiscal_report_set *report) {
    if (report->kind == BOOKS_REPORT_PAYMENTS) {
        return (report->flags & BOOKS_REPORT_OTHER_GROUPS) == 0 && fiscal_all_zero(report->rates, sizeof report->rates);
    }
    if (report->rates[FISCAL_GROUP_A] != 0) return false;
    for (size_t group = 0; group < BOOKS_RATES; group++) {
        if (report->rates[group] > BOOKS_RATE_MAX) return false;
    }
    return true;
}

static bool identity_fits(const books_fiscal_report_set *report) {
    bool kind_fits = report->kind == BOOKS_REPORT_PAYMENTS || report->kind == BOOKS_REPORT_VAT;
    bool source_fits = report->source == BOOKS_REPORT_PRINTED || report->source == BOOKS_REPORT_ZSUM;
    return report->device != 0 && kind_fits && source_fits;
}

static bool marks_fit(const books_fiscal_report_set *report) {
    if (report->currency == 0 || report->currency > BOOKS_CURRENCY_MAX) return false;
    if ((report->flags & ~FISCAL_FLAGS_ALL) != 0 || (report->review & ~BOOKS_REVIEW_ALL) != 0) return false;
    return report->source != BOOKS_REPORT_ZSUM || report->file == 0;
}

uint8_t fiscal_report_field_problem(const books_fiscal_report_set *report) {
    if (!identity_fits(report) || !marks_fit(report)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    return rates_fit_kind(report) ? FISCAL_VALID : BOOKS_FISCAL_REJECT_BAD_FIELD;
}

static bool z_numbers_ok(const books_fiscal_report_set *report) {
    uint64_t span;
    if (report->first_z > report->last_z) return false;
    if (report->z_count == 0) return report->first_z == 0 && report->last_z == 0;
    if (report->last_z == 0) return report->source == BOOKS_REPORT_PRINTED;
    span = (uint64_t)report->last_z - report->first_z + 1u;
    return report->z_count <= span;
}

static bool amounts_ok(const books_fiscal_report_set *report) {
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        if (fiscal_magnitude(report->amounts[index]) > FISCAL_AMOUNT_MAX_CENTS) return false;
    }
    return true;
}

uint8_t fiscal_report_range_problem(const books_fiscal_report_set *report) {
    if (!fiscal_month_ok(report->month_day) || !z_numbers_ok(report)) return BOOKS_FISCAL_REJECT_BAD_DATE;
    if (!amounts_ok(report)) return BOOKS_FISCAL_REJECT_BAD_AMOUNT;
    return FISCAL_VALID;
}
