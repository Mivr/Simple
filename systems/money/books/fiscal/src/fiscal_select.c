#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/fiscal/src/fiscal_glue.h"

enum { FISCAL_MONTH_TEXT = 7, FISCAL_MONTHS_A_YEAR = 12, FISCAL_DECIMAL = 10, FISCAL_HELD_EUR = 978, FISCAL_HELD_BGN = 975 };

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t fiscal_devices_used(const fiscal_book *book) {
    return clamp(book->n_devices, FISCAL_DEVICES_CAP);
}

uint32_t fiscal_reports_used(const fiscal_book *book) {
    return clamp(book->n_reports, FISCAL_REPORTS_CAP);
}

static int order(int64_t left, int64_t right) {
    return (left > right) - (left < right);
}

static int compare_keys(const books_fiscal_report_set *left, const books_fiscal_report_set *right) {
    int result = order(left->month_day, right->month_day);
    if (result == 0) result = order(left->device, right->device);
    if (result == 0) result = order(left->kind, right->kind);
    if (result == 0) result = order(left->currency, right->currency);
    if (result == 0) result = order(left->source, right->source);
    return result;
}

bool fiscal_same_key(const books_fiscal_report_set *left, const books_fiscal_report_set *right) {
    return compare_keys(left, right) == 0;
}

uint32_t fiscal_report_at(const fiscal_book *book, const books_fiscal_report_set *key) {
    uint32_t low = 0;
    uint32_t high = fiscal_reports_used(book);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (compare_keys(&book->reports[middle], key) < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

const books_fiscal_device_set *fiscal_device(const fiscal_book *book, uint8_t device) {
    if (book == NULL || device == 0 || device > fiscal_devices_used(book)) return NULL;
    return &book->devices[device - 1u];
}

core_str_t fiscal_device_label(const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *held = fiscal_device(book, device);
    if (held == NULL || held->label_len == 0u) return (core_str_t){NULL, 0};
    return (core_str_t){held->label, held->label_len < BOOKS_DEVICE_LABEL_MAX ? held->label_len : BOOKS_DEVICE_LABEL_MAX};
}

size_t fiscal_devices(const fiscal_book *book, const books_fiscal_device_set **out, size_t cap) {
    size_t count;
    if (book == NULL || out == NULL) return 0;
    count = fiscal_devices_used(book);
    if (count > cap) count = cap;
    for (size_t position = 0; position < count; position++) out[position] = &book->devices[position];
    return count;
}

static bool in_use_between(const books_fiscal_device_set *device, int32_t first_day, int32_t last_day) {
    return device->from_day <= last_day && (device->to_day == 0 || device->to_day >= first_day);
}

static bool serial_asked(core_str_t serial, int32_t day) {
    if (serial.ptr == NULL || serial.len == 0 || serial.len > BOOKS_SERIAL_MAX) return false;
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX;
}

const books_fiscal_device_set *fiscal_device_by_serial(const fiscal_book *book, core_str_t serial, int32_t day) {
    uint32_t used;
    if (book == NULL || !serial_asked(serial, day)) return NULL;
    used = fiscal_devices_used(book);
    for (uint32_t position = 0; position < used; position++) {
        const books_fiscal_device_set *device = &book->devices[position];
        if (device->serial_len != serial.len || memcmp(device->serial, serial.ptr, serial.len) != 0) continue;
        if (in_use_between(device, day, day)) return device;
    }
    return NULL;
}

bool fiscal_active(const fiscal_book *book, uint8_t device, int32_t month_day) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    if (record == NULL || !fiscal_month_ok(month_day)) return false;
    return in_use_between(record, month_day, eutime_month_next(month_day) - 1);
}

static books_fiscal_report_set key_record(const fiscal_key *key) {
    books_fiscal_report_set record;
    memset(&record, 0, sizeof record);
    record.device = key->device;
    record.kind = key->kind;
    record.month_day = key->month_day;
    record.currency = key->currency;
    record.source = key->source;
    return record;
}

const books_fiscal_report_set *fiscal_report(const fiscal_book *book, const fiscal_key *key) {
    books_fiscal_report_set record;
    uint32_t position;
    if (book == NULL || key == NULL) return NULL;
    record = key_record(key);
    position = fiscal_report_at(book, &record);
    if (position >= fiscal_reports_used(book)) return NULL;
    return fiscal_same_key(&book->reports[position], &record) ? &book->reports[position] : NULL;
}

static bool same_but_currency(const books_fiscal_report_set *report, const books_fiscal_report_set *key) {
    return report->month_day == key->month_day && report->device == key->device && report->kind == key->kind;
}

const books_fiscal_report_set *fiscal_report_any(const fiscal_book *book, const fiscal_key *key) {
    fiscal_key euro_key = *key;
    books_fiscal_report_set record = key_record(key);
    const books_fiscal_report_set *euro;
    uint32_t used = fiscal_reports_used(book);
    euro_key.currency = FISCAL_EURO;
    euro = fiscal_report(book, &euro_key);
    if (euro != NULL) return euro;
    record.currency = 0;
    record.source = 0;
    for (uint32_t position = fiscal_report_at(book, &record); position < used; position++) {
        const books_fiscal_report_set *report = &book->reports[position];
        if (!same_but_currency(report, &record)) return NULL;
        if (report->source == key->source) return report;
    }
    return NULL;
}

void fiscal_hold(const fiscal_book *book, uint8_t device, int32_t month_day, fiscal_held *held) {
    fiscal_key key = {.month_day = month_day, .device = device};
    for (unsigned kind = 0; kind < FISCAL_KINDS; kind++) {
        for (unsigned source = 0; source < FISCAL_SOURCES; source++) {
            key.kind = (uint8_t)(kind + BOOKS_REPORT_PAYMENTS);
            key.source = (uint8_t)(source + BOOKS_REPORT_PRINTED);
            held->report[kind][source] = fiscal_report_any(book, &key);
        }
    }
}

static int32_t digits_of(const char *text, size_t count) {
    int32_t value = 0;
    for (size_t position = 0; position < count; position++) value = value * FISCAL_DECIMAL + (text[position] - '0');
    return value;
}

int32_t fiscal_month_index(int32_t month_day) {
    char text[FISCAL_MONTH_TEXT];
    int32_t index;
    if (!fiscal_month_ok(month_day)) return -1;
    if (eutime_month_to_text(month_day, text, sizeof text) != FISCAL_MONTH_TEXT) return -1;
    index = (digits_of(text, 4) - FISCAL_FIRST_YEAR) * FISCAL_MONTHS_A_YEAR + digits_of(text + 5, 2) - 1;
    return index >= 0 && index < FISCAL_MONTHS ? index : -1;
}

bool fiscal_month_closed(const fiscal_book *book, int32_t day) {
    int32_t index;
    if (book == NULL) return false;
    index = fiscal_month_index(eutime_month_first(day));
    if (index < 0) return false;
    return (book->closed[(uint32_t)index / 64u] >> ((uint32_t)index % 64u) & 1u) != 0;
}

size_t fiscal_reports_held(const fiscal_book *book, const fiscal_key *key, const books_fiscal_report_set **held, size_t cap) {
    static const uint8_t sources[] = {BOOKS_REPORT_PRINTED, BOOKS_REPORT_ZSUM};
    static const uint16_t currencies[] = {FISCAL_HELD_EUR, FISCAL_HELD_BGN};
    size_t count = 0;
    fiscal_key asked;
    if (key == NULL || held == NULL) return 0;
    asked = *key;
    for (size_t source = 0; source < sizeof sources / sizeof sources[0]; source++) {
        for (size_t currency = 0; currency < sizeof currencies / sizeof currencies[0] && count < cap; currency++) {
            asked.source = sources[source];
            asked.currency = currencies[currency];
            held[count] = fiscal_report(book, &asked);
            if (held[count] != NULL) count++;
        }
    }
    return count;
}
