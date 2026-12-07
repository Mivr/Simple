#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_model.h"

enum { UNIX_SHIFT = 719468, ERA_DAYS = 146097, ERA_YEARS = 400, MONTHS_A_YEAR = 12 };

model_date model_civil(int32_t day) {
    int64_t shifted = (int64_t)day + UNIX_SHIFT;
    int64_t era = (shifted >= 0 ? shifted : shifted - (ERA_DAYS - 1)) / ERA_DAYS;
    int64_t of_era = shifted - era * ERA_DAYS;
    int64_t year_of_era = (of_era - of_era / 1460 + of_era / 36524 - of_era / (ERA_DAYS - 1)) / 365;
    int64_t of_year = of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t shifted_month = (5 * of_year + 2) / 153;
    int64_t month = shifted_month < 10 ? shifted_month + 3 : shifted_month - 9;
    model_date date = {.year = (int32_t)(year_of_era + era * ERA_YEARS + (month <= 2 ? 1 : 0)),
                       .month = (int32_t)month,
                       .day = (int32_t)(of_year - (153 * shifted_month + 2) / 5 + 1)};
    return date;
}

int32_t model_day_of(model_date date) {
    int64_t year = (int64_t)date.year - (date.month <= 2 ? 1 : 0);
    int64_t era = (year >= 0 ? year : year - (ERA_YEARS - 1)) / ERA_YEARS;
    int64_t year_of_era = year - era * ERA_YEARS;
    int64_t of_year = (153 * (date.month > 2 ? date.month - 3 : date.month + 9) + 2) / 5 + date.day - 1;
    int64_t of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + of_year;
    return (int32_t)(era * ERA_DAYS + of_era - UNIX_SHIFT);
}

bool model_first_of_month(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX && model_civil(day).day == 1;
}

static int32_t month_slot(int32_t month_day) {
    model_date date = model_civil(month_day);
    int32_t slot = (date.year - FISCAL_FIRST_YEAR) * MONTHS_A_YEAR + date.month - 1;
    return slot >= 0 && slot < FISCAL_MONTHS ? slot : -1;
}

bool fiscal_model_closed(const fiscal_book *book, int32_t month_day) {
    int32_t slot = model_first_of_month(month_day) ? month_slot(month_day) : -1;
    if (slot < 0) return false;
    return ((book->closed[slot / 64] >> (slot % 64)) & 1u) == 1u;
}

void fiscal_model_mark(fiscal_book *book, int32_t month_day, bool closed) {
    int32_t slot = model_first_of_month(month_day) ? month_slot(month_day) : -1;
    uint64_t bit;
    if (slot < 0) return;
    bit = (uint64_t)1u << (slot % 64);
    book->closed[slot / 64] = closed ? (book->closed[slot / 64] | bit) : (book->closed[slot / 64] & ~bit);
}

uint32_t model_devices_used(const fiscal_book *book) {
    return book->n_devices > FISCAL_DEVICES_CAP ? FISCAL_DEVICES_CAP : book->n_devices;
}

uint32_t model_reports_used(const fiscal_book *book) {
    return book->n_reports > FISCAL_REPORTS_CAP ? FISCAL_REPORTS_CAP : book->n_reports;
}

const books_fiscal_device_set *fiscal_model_device(const fiscal_book *book, uint32_t number) {
    if (number < 1 || number > model_devices_used(book)) return NULL;
    return &book->devices[number - 1];
}

static int64_t key_part(const books_fiscal_report_set *report, uint32_t part) {
    switch (part) {
    case 0: return report->month_day;
    case 1: return report->device;
    case 2: return report->kind;
    case 3: return report->currency;
    default: return report->source;
    }
}

static int key_order(const books_fiscal_report_set *left, const books_fiscal_report_set *right) {
    for (uint32_t part = 0; part < 5; part++) {
        if (key_part(left, part) != key_part(right, part)) return key_part(left, part) < key_part(right, part) ? -1 : 1;
    }
    return 0;
}

uint32_t fiscal_model_position(const fiscal_book *book, const books_fiscal_report_set *key) {
    uint32_t used = model_reports_used(book);
    uint32_t position = 0;
    while (position < used && key_order(&book->reports[position], key) < 0) position++;
    return position;
}

const books_fiscal_report_set *fiscal_model_held(const fiscal_book *book, const books_fiscal_report_set *key) {
    uint32_t position = fiscal_model_position(book, key);
    if (position >= model_reports_used(book) || key_order(&book->reports[position], key) != 0) return NULL;
    return &book->reports[position];
}

bool fiscal_model_active(const books_fiscal_device_set *device, int32_t month_day) {
    model_date next = model_civil(month_day);
    int32_t last_day;
    next.month++;
    if (next.month > MONTHS_A_YEAR) {
        next.month = 1;
        next.year++;
    }
    last_day = model_day_of(next) - 1;
    return device->from_day <= last_day && (device->to_day == 0 || device->to_day >= month_day);
}

void fiscal_model_count(fiscal_book *book) {
    if (book->n_rejected != UINT32_MAX) book->n_rejected += 1u;
}

static void fold_device(fiscal_book *book, const books_fiscal_device_set *device) {
    uint32_t used = model_devices_used(book);
    uint32_t highest = used + 1u < FISCAL_DEVICES_CAP ? used + 1u : FISCAL_DEVICES_CAP;
    if (model_device_fault(device) != MODEL_FINE || device->device < 1 || device->device > highest) {
        fiscal_model_count(book);
        return;
    }
    book->devices[device->device - 1] = *device;
    if (device->device > used) book->n_devices = device->device;
}

static void fold_report(fiscal_book *book, const books_fiscal_report_set *report) {
    uint32_t used = model_reports_used(book);
    uint32_t position;
    bool sound = model_report_fault(report) == MODEL_FINE && model_report_range_fault(report) == MODEL_FINE;
    if (!sound || fiscal_model_device(book, report->device) == NULL) {
        fiscal_model_count(book);
        return;
    }
    position = fiscal_model_position(book, report);
    if (fiscal_model_held(book, report) != NULL) {
        book->reports[position] = *report;
        return;
    }
    if (used == FISCAL_REPORTS_CAP) {
        fiscal_model_count(book);
        return;
    }
    for (uint32_t row = used; row > position; row--) book->reports[row] = book->reports[row - 1];
    book->reports[position] = *report;
    book->n_reports = used + 1u;
}

void fiscal_model_fold(fiscal_book *book, uint16_t kind, const unsigned char *bytes) {
    books_fiscal_device_set device;
    books_fiscal_report_set report;
    int32_t month_day;
    if (kind == BOOKS_FISCAL_DEVICE_SET) {
        memcpy(&device, bytes, sizeof device);
        fold_device(book, &device);
    } else if (kind == BOOKS_FISCAL_REPORT_SET) {
        memcpy(&report, bytes, sizeof report);
        fold_report(book, &report);
    } else if (kind == BOOKS_FISCAL_REJECTED) {
        fiscal_model_count(book);
    } else if (kind == BOOKS_MONTHEND_CLOSED || kind == BOOKS_MONTHEND_REOPENED) {
        memcpy(&month_day, bytes, sizeof month_day);
        fiscal_model_mark(book, month_day, kind == BOOKS_MONTHEND_CLOSED);
    }
}
