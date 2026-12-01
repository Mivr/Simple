#include "systems/club/books/fiscal/tests/fifx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { SIXTH = 6, HALF_SIXTH = 3 };

static const char k_memory[] = "50000101";

static const ev_type_t *row_in(const ev_type_t *types, size_t count, uint16_t type) {
    size_t row;
    for (row = 0; row < count; row++) {
        if (types[row].id == type) return &types[row];
    }
    return NULL;
}

static const ev_type_t *any_row(uint16_t type) {
    const ev_type_t *row = row_in(fiscal_types, fiscal_n_types, type);
    if (row == NULL) row = row_in(monthend_types, monthend_n_types, type);
    if (row == NULL) row = row_in(sales_types, sales_n_types, type);
    return row;
}

ev_t fifx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    const ev_type_t *row = any_row(type);
    memset(&event, 0, sizeof event);
    if (row == NULL || !ev_put(&event, row, payload, bytes)) memset(&event, 0xEE, sizeof event);
    return event;
}

int32_t fifx_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int32_t fifx_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t fifx_day_of(int32_t month_first, int32_t day_of_month) {
    return month_first + day_of_month - 1;
}

int32_t fifx_next(int32_t month_first) {
    return eutime_month_next(month_first);
}

void fifx_text(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text);
    if (size > capacity) size = capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

fiscal_device_t fifx_device(const char *label, const char *serial, uint8_t register_kind, uint8_t mirror,
                            int32_t from_day) {
    fiscal_device_t device;
    memset(&device, 0, sizeof device);
    device.register_kind = register_kind;
    device.mirror = mirror;
    device.pos_register = mirror == FISCAL_MIRROR_POS ? FIFX_POS_REGISTER : 0;
    device.vendor = mirror == FISCAL_MIRROR_POS ? FISCAL_VENDOR_DAISY : FISCAL_VENDOR_DATECS;
    device.from_day = from_day;
    fifx_text(device.label, sizeof device.label, &device.label_len, label);
    fifx_text(device.serial, sizeof device.serial, &device.serial_len, serial);
    fifx_text(device.memory, sizeof device.memory, &device.memory_len, k_memory);
    return device;
}

static fiscal_report_t report_of(uint8_t device, uint8_t kind, int32_t month_day, uint8_t source) {
    fiscal_report_t report;
    memset(&report, 0, sizeof report);
    report.device = device;
    report.kind = kind;
    report.currency = FIFX_EURO;
    report.month_day = month_day;
    report.source = source;
    report.file = source == FISCAL_SOURCE_PRINTED ? (uint32_t)(FIFX_FILE_BASE + device * 2u + kind) : 0;
    return report;
}

fiscal_report_t fifx_payments(uint8_t device, int32_t month_day, uint8_t source, int64_t cash, int64_t card) {
    fiscal_report_t report = report_of(device, FISCAL_REPORT_PAYMENTS, month_day, source);
    report.amounts[FISCAL_PAY_CASH] = cash;
    report.amounts[FISCAL_PAY_CARD] = card;
    report.amounts[FISCAL_PAY_TOTAL] = cash + card;
    return report;
}

fiscal_report_t fifx_vat(uint8_t device, int32_t month_day, uint8_t source, int64_t group_a, int64_t group_b) {
    fiscal_report_t report = report_of(device, FISCAL_REPORT_VAT, month_day, source);
    report.amounts[FISCAL_GROUP_A] = group_a;
    report.amounts[FISCAL_GROUP_B] = group_b;
    report.amounts[FISCAL_VAT_TOTAL] = (group_b + HALF_SIXTH) / SIXTH;
    report.rates[FISCAL_GROUP_B] = 2000;
    report.rates[FISCAL_GROUP_V] = 2000;
    report.rates[FISCAL_GROUP_G] = 900;
    return report;
}

void fifx_z(fiscal_report_t *report, uint32_t first_z, uint32_t last_z, uint8_t z_count) {
    report->first_z = first_z;
    report->last_z = last_z;
    report->z_count = z_count;
}
