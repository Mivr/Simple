#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/fiscal/src/fiscal_internal.h"

enum { FISCAL_FLAGS_ALL = FISCAL_FLAG_CHECKED | FISCAL_FLAG_OTHER_GROUPS };

const ev_type_t *fiscal_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < fiscal_n_types; row++) {
        if (fiscal_types[row].id == type_id) return &fiscal_types[row];
    }
    return NULL;
}

bool fiscal_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

bool fiscal_month_ok(int32_t month_day) {
    if (month_day < FISCAL_DAY_MIN || month_day > FISCAL_DAY_MAX) return false;
    return eutime_month_first(month_day) == month_day;
}

int64_t fiscal_magnitude(int64_t cents) {
    if (cents > FISCAL_AMOUNT_MAX_CENTS || cents < -FISCAL_AMOUNT_MAX_CENTS) return FISCAL_AMOUNT_MAX_CENTS + 1;
    return cents < 0 ? -cents : cents;
}

uint8_t fiscal_held_bit(uint8_t kind, uint8_t source) {
    unsigned kind_index = (unsigned)(kind - FISCAL_REPORT_PAYMENTS);
    unsigned source_index = (unsigned)(source - FISCAL_SOURCE_PRINTED);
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
    size_t position;
    if (length < min_len || length > capacity) return false;
    for (position = 0; position < length; position++) {
        if (!upper_or_digit(text[position])) return false;
    }
    return fiscal_all_zero(text + length, capacity - length);
}

static bool label_ok(const char *text, size_t capacity, uint8_t length) {
    size_t position;
    if (length < 1 || length > capacity) return false;
    for (position = 0; position < length; position++) {
        if (!label_symbol(text[position], position)) return false;
    }
    return fiscal_all_zero(text + length, capacity - length);
}

static bool kinds_ok(const fiscal_device_t *device) {
    return device->register_kind >= SALES_REG_DOOR && device->register_kind <= SALES_REG_OTHER &&
           device->vendor >= FISCAL_VENDOR_DATECS && device->vendor <= FISCAL_VENDOR_OTHER &&
           device->mirror >= FISCAL_MIRROR_POS && device->mirror <= FISCAL_MIRROR_NONE;
}

static bool mirror_fits(const fiscal_device_t *device) {
    if (device->mirror == FISCAL_MIRROR_NONE) return device->pos_register == 0;
    return device->pos_register != 0 &&
           (device->register_kind == SALES_REG_DOOR || device->register_kind == SALES_REG_BAR);
}

static bool device_texts_ok(const fiscal_device_t *device) {
    return code_ok(device->serial, sizeof device->serial, device->serial_len, 1u) &&
           code_ok(device->memory, sizeof device->memory, device->memory_len, 0u) &&
           label_ok(device->label, sizeof device->label, device->label_len);
}

static bool device_days_ok(const fiscal_device_t *device) {
    if (device->from_day < FISCAL_DAY_MIN || device->from_day > FISCAL_DAY_MAX) return false;
    if (device->to_day == 0) return true;
    return device->to_day >= device->from_day && device->to_day <= FISCAL_DAY_MAX;
}

uint8_t fiscal_device_problem(const fiscal_device_t *device) {
    if (!kinds_ok(device) || !mirror_fits(device) || !device_texts_ok(device)) return FISCAL_REJECT_BAD_FIELD;
    if (!fiscal_all_zero(device->reserved, sizeof device->reserved)) return FISCAL_REJECT_BAD_FIELD;
    if (!device_days_ok(device)) return FISCAL_REJECT_BAD_DATE;
    return FISCAL_VALID;
}

static bool rates_fit_kind(const fiscal_report_t *report) {
    size_t group;
    if (report->kind == FISCAL_REPORT_PAYMENTS) {
        return (report->flags & FISCAL_FLAG_OTHER_GROUPS) == 0 && fiscal_all_zero(report->rates, sizeof report->rates);
    }
    if (report->rates[FISCAL_GROUP_A] != 0) return false;
    for (group = 0; group < FISCAL_RATES; group++) {
        if (report->rates[group] > FISCAL_RATE_MAX) return false;
    }
    return true;
}

uint8_t fiscal_report_field_problem(const fiscal_report_t *report) {
    bool kind_ok = report->kind == FISCAL_REPORT_PAYMENTS || report->kind == FISCAL_REPORT_VAT;
    bool source_ok = report->source == FISCAL_SOURCE_PRINTED || report->source == FISCAL_SOURCE_ZSUM;
    if (report->device == 0 || !kind_ok || !source_ok) return FISCAL_REJECT_BAD_FIELD;
    if (report->currency == 0 || report->currency > FISCAL_CURRENCY_MAX) return FISCAL_REJECT_BAD_FIELD;
    if ((report->flags & ~FISCAL_FLAGS_ALL) != 0 || (report->review & ~FISCAL_REVIEW_MASK) != 0) {
        return FISCAL_REJECT_BAD_FIELD;
    }
    if (report->source == FISCAL_SOURCE_ZSUM && report->file != 0) return FISCAL_REJECT_BAD_FIELD;
    return rates_fit_kind(report) ? FISCAL_VALID : FISCAL_REJECT_BAD_FIELD;
}

static bool z_numbers_ok(const fiscal_report_t *report) {
    uint64_t span;
    if (report->first_z > report->last_z) return false;
    if (report->z_count == 0) return report->first_z == 0 && report->last_z == 0;
    if (report->last_z == 0) return report->source == FISCAL_SOURCE_PRINTED;
    span = (uint64_t)report->last_z - report->first_z + 1u;
    return report->z_count <= span;
}

static bool amounts_ok(const fiscal_report_t *report) {
    size_t index;
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        if (fiscal_magnitude(report->amounts[index]) > FISCAL_AMOUNT_MAX_CENTS) return false;
    }
    return true;
}

uint8_t fiscal_report_range_problem(const fiscal_report_t *report) {
    if (!fiscal_month_ok(report->month_day) || !z_numbers_ok(report)) return FISCAL_REJECT_BAD_DATE;
    if (!amounts_ok(report)) return FISCAL_REJECT_BAD_AMOUNT;
    return FISCAL_VALID;
}
