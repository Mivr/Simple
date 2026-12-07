#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_model.h"

enum { TEXT_CODE = 0, TEXT_LABEL = 1, FILE_MAX = 8192, RATE_LIMIT = 2500 };

bool fiscal_model_zero(const void *bytes, uint32_t length) {
    const unsigned char *cursor = bytes;
    for (uint32_t index = 0; index < length; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

static bool letter_fits(char symbol, uint32_t style, uint32_t position) {
    bool digit = symbol >= '0' && symbol <= '9';
    if (style == TEXT_CODE) return digit || (symbol >= 'A' && symbol <= 'Z');
    if (symbol >= 'a' && symbol <= 'z') return true;
    return position != 0 && (digit || symbol == '-');
}

static bool text_fits(const char *text, uint32_t length, uint32_t least, uint32_t style) {
    if (length < least || length > BOOKS_SERIAL_MAX) return false;
    for (uint32_t position = 0; position < length; position++) {
        if (!letter_fits(text[position], style, position)) return false;
    }
    return fiscal_model_zero(text + length, BOOKS_SERIAL_MAX - length);
}

static bool device_kinds_fine(const books_fiscal_device_set *device) {
    if (device->register_kind < 1 || device->register_kind > 3) return false;
    if (device->vendor < 1 || device->vendor > 3 || device->mirror < 1 || device->mirror > 2) return false;
    if (device->mirror == BOOKS_MIRROR_NONE) return device->pos_register == 0;
    return device->pos_register != 0 && device->register_kind != 3;
}

static bool device_shape_fine(const books_fiscal_device_set *device) {
    if (!device_kinds_fine(device)) return false;
    if (!text_fits(device->serial, device->serial_len, 1, TEXT_CODE)) return false;
    if (!text_fits(device->memory, device->memory_len, 0, TEXT_CODE)) return false;
    if (!text_fits(device->label, device->label_len, 1, TEXT_LABEL)) return false;
    return fiscal_model_zero(device->reserved, sizeof device->reserved);
}

uint8_t model_device_fault(const books_fiscal_device_set *device) {
    bool from_fine = device->from_day >= BOOKS_DAY_MIN && device->from_day <= BOOKS_DAY_MAX;
    bool to_fine = device->to_day == 0 || (device->to_day >= device->from_day && device->to_day <= BOOKS_DAY_MAX);
    if (!device_shape_fine(device)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    return from_fine && to_fine ? MODEL_FINE : BOOKS_FISCAL_REJECT_BAD_DATE;
}

static bool rates_fine(const books_fiscal_report_set *report) {
    for (uint32_t group = 0; group < BOOKS_RATES; group++) {
        if (report->kind == BOOKS_REPORT_PAYMENTS && report->rates[group] != 0) return false;
        if (report->rates[group] > RATE_LIMIT) return false;
    }
    if (report->kind == BOOKS_REPORT_PAYMENTS) return (report->flags & BOOKS_REPORT_OTHER_GROUPS) == 0;
    return report->rates[0] == 0;
}

static bool report_names_fine(const books_fiscal_report_set *report) {
    if (report->device == 0 || report->kind < 1 || report->kind > 2) return false;
    return report->source >= 1 && report->source <= 2;
}

uint8_t model_report_fault(const books_fiscal_report_set *report) {
    if (!report_names_fine(report)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (report->currency < 1 || report->currency > BOOKS_CURRENCY_MAX) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (report->flags > BOOKS_REPORT_FLAGS_ALL || report->review > BOOKS_REVIEW_ALL) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (report->source == BOOKS_REPORT_ZSUM && report->file != 0) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    return rates_fine(report) ? MODEL_FINE : BOOKS_FISCAL_REJECT_BAD_FIELD;
}

static bool counts_fine(const books_fiscal_report_set *report) {
    if (report->first_z > report->last_z) return false;
    if (report->z_count == 0) return report->last_z == 0;
    if (report->last_z == 0) return report->source == BOOKS_REPORT_PRINTED;
    return (uint64_t)report->z_count <= (uint64_t)report->last_z - (uint64_t)report->first_z + 1u;
}

uint8_t model_report_range_fault(const books_fiscal_report_set *report) {
    if (!model_first_of_month(report->month_day) || !counts_fine(report)) return BOOKS_FISCAL_REJECT_BAD_DATE;
    for (uint32_t index = 0; index < BOOKS_AMOUNTS; index++) {
        int64_t amount = report->amounts[index];
        if (amount > FISCAL_AMOUNT_MAX_CENTS || amount < -FISCAL_AMOUNT_MAX_CENTS) return BOOKS_FISCAL_REJECT_BAD_AMOUNT;
    }
    return MODEL_FINE;
}

bool model_call_fine(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX || call->address.system < 1 || call->address.system > CALL_SYSTEM_MAX) {
        return false;
    }
    return call->address.slot >= 1 && call->address.slot <= CALL_SLOT_MAX;
}

static bool within(int64_t value, int64_t low, int64_t high) {
    return value >= low && value <= high;
}

static bool device_request_sizes(const books_monthend_set_device *request) {
    if (!within(request->from_day, 0, BOOKS_DAY_MAX) || !within(request->to_day, 0, BOOKS_DAY_MAX)) return false;
    if (request->serial_len > BOOKS_SERIAL_MAX || request->memory_len > BOOKS_MEMORY_MAX) return false;
    return request->label_len <= BOOKS_DEVICE_LABEL_MAX;
}

static bool device_request_in_ranges(const books_monthend_set_device *request) {
    if (!model_call_fine(&request->call) || !device_request_sizes(request)) return false;
    if (request->device > BOOKS_DEVICES_MAX || request->register_kind > 3 || request->vendor > 3) return false;
    if (request->mirror > 2 || request->given > BOOKS_DEVICE_GIVEN_ALL) return false;
    return fiscal_model_zero(request->reserved, sizeof request->reserved);
}

static bool report_request_names(const books_monthend_submit_fiscal_report *request) {
    if (!within(request->device, 1, BOOKS_DEVICES_MAX) || !within(request->kind, 1, 2)) return false;
    if (!within(request->source, 1, 2) || !within(request->currency, 1, BOOKS_CURRENCY_MAX)) return false;
    return within(request->month_day, BOOKS_DAY_MIN, BOOKS_DAY_MAX) && request->file <= FILE_MAX;
}

static bool report_request_in_ranges(const books_monthend_submit_fiscal_report *request) {
    if (!model_call_fine(&request->call) || !report_request_names(request)) return false;
    if (request->flags > BOOKS_REPORT_FLAGS_ALL || request->review > BOOKS_REVIEW_ALL) return false;
    if (request->figures_given > BOOKS_FIGURES_GIVEN_ALL) return false;
    for (uint32_t group = 0; group < BOOKS_RATES; group++) {
        if (request->rates[group] > RATE_LIMIT) return false;
    }
    return fiscal_model_zero(request->reserved, sizeof request->reserved);
}

bool fiscal_model_in_ranges(uint16_t kind, const unsigned char *bytes) {
    books_monthend_set_device device;
    books_monthend_submit_fiscal_report report;
    if (kind == BOOKS_MONTHEND_SET_DEVICE) {
        memcpy(&device, bytes, sizeof device);
        return device_request_in_ranges(&device);
    }
    memcpy(&report, bytes, sizeof report);
    return report_request_in_ranges(&report);
}
