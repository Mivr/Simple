#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/fiscal/src/fiscal_internal.h"

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t fiscal_devices_used(const fiscal_slice_t *slice) {
    return clamp(slice->n_devices, FISCAL_DEVICES_CAP);
}

uint32_t fiscal_reports_used(const fiscal_slice_t *slice) {
    return clamp(slice->n_reports, FISCAL_REPORTS_CAP);
}

static int order(int64_t left, int64_t right) {
    return (left > right) - (left < right);
}

static int compare_keys(const fiscal_report_t *left, const fiscal_report_t *right) {
    int result = order(left->month_day, right->month_day);
    if (result == 0) result = order(left->device, right->device);
    if (result == 0) result = order(left->kind, right->kind);
    if (result == 0) result = order(left->currency, right->currency);
    if (result == 0) result = order(left->source, right->source);
    return result;
}

bool fiscal_same_key(const fiscal_report_t *left, const fiscal_report_t *right) {
    return compare_keys(left, right) == 0;
}

uint32_t fiscal_report_at(const fiscal_slice_t *slice, const fiscal_report_t *key) {
    uint32_t low = 0, high = fiscal_reports_used(slice);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (compare_keys(&slice->reports[middle], key) < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

const fiscal_device_t *fiscal_device(const fiscal_slice_t *slice, uint8_t device) {
    if (slice == NULL || device == 0 || device > fiscal_devices_used(slice)) return NULL;
    return &slice->devices[device - 1u];
}

size_t fiscal_devices(const fiscal_slice_t *slice, const fiscal_device_t **out, size_t cap) {
    size_t count, position;
    if (slice == NULL || out == NULL) return 0;
    count = fiscal_devices_used(slice);
    if (count > cap) count = cap;
    for (position = 0; position < count; position++) out[position] = &slice->devices[position];
    return count;
}

static bool in_use_between(const fiscal_device_t *device, int32_t first_day, int32_t last_day) {
    return device->from_day <= last_day && (device->to_day == 0 || device->to_day >= first_day);
}

const fiscal_device_t *fiscal_device_by_serial(const fiscal_slice_t *slice, core_str_t serial, int32_t day) {
    uint32_t used, position;
    if (slice == NULL || serial.ptr == NULL || serial.len == 0 || serial.len > FISCAL_SERIAL_MAX) return NULL;
    if (day < FISCAL_DAY_MIN || day > FISCAL_DAY_MAX) return NULL;
    used = fiscal_devices_used(slice);
    for (position = 0; position < used; position++) {
        const fiscal_device_t *device = &slice->devices[position];
        if (device->serial_len != serial.len || memcmp(device->serial, serial.ptr, serial.len) != 0) continue;
        if (in_use_between(device, day, day)) return device;
    }
    return NULL;
}

bool fiscal_active(const fiscal_slice_t *slice, uint8_t device, int32_t month_day) {
    const fiscal_device_t *record = fiscal_device(slice, device);
    if (record == NULL || !fiscal_month_ok(month_day)) return false;
    return in_use_between(record, month_day, eutime_month_next(month_day) - 1);
}

const fiscal_report_t *fiscal_report(const fiscal_slice_t *slice, uint8_t device, uint8_t kind, int32_t month_day,
                                     uint16_t currency, uint8_t source) {
    fiscal_report_t key;
    uint32_t position;
    if (slice == NULL) return NULL;
    memset(&key, 0, sizeof key);
    key.device = device;
    key.kind = kind;
    key.month_day = month_day;
    key.currency = currency;
    key.source = source;
    position = fiscal_report_at(slice, &key);
    if (position >= fiscal_reports_used(slice)) return NULL;
    return fiscal_same_key(&slice->reports[position], &key) ? &slice->reports[position] : NULL;
}

static bool same_report_but_currency(const fiscal_report_t *report, const fiscal_report_t *key) {
    return report->month_day == key->month_day && report->device == key->device && report->kind == key->kind;
}

const fiscal_report_t *fiscal_report_any(const fiscal_slice_t *slice, uint8_t device, uint8_t kind, int32_t month_day,
                                         uint8_t source) {
    const fiscal_report_t *euro = fiscal_report(slice, device, kind, month_day, FISCAL_EURO, source);
    fiscal_report_t key;
    uint32_t position, used = fiscal_reports_used(slice);
    if (euro != NULL) return euro;
    memset(&key, 0, sizeof key);
    key.device = device;
    key.kind = kind;
    key.month_day = month_day;
    for (position = fiscal_report_at(slice, &key); position < used; position++) {
        const fiscal_report_t *report = &slice->reports[position];
        if (!same_report_but_currency(report, &key)) return NULL;
        if (report->source == source) return report;
    }
    return NULL;
}

void fiscal_hold(const fiscal_slice_t *slice, uint8_t device, int32_t month_day, fiscal_held_t *held) {
    unsigned kind, source;
    for (kind = 0; kind < FISCAL_KINDS; kind++) {
        for (source = 0; source < FISCAL_SOURCES; source++) {
            held->report[kind][source] = fiscal_report_any(slice, device, (uint8_t)(kind + FISCAL_REPORT_PAYMENTS),
                                                           month_day, (uint8_t)(source + FISCAL_SOURCE_PRINTED));
        }
    }
}
