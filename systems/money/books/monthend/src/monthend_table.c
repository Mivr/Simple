#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/src/monthend_glue.h"

static uint32_t clamped(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t monthend_months_stored(const monthend_months *months) {
    return months == NULL ? 0u : clamped(months->n_months, MONTHEND_MONTHS_CAP);
}

uint32_t monthend_marks_stored(const monthend_months *months) {
    return months == NULL ? 0u : clamped(months->n_marks, MONTHEND_MARKS_CAP);
}

uint32_t monthend_classes_stored(const monthend_months *months) {
    return months == NULL ? 0u : clamped(months->n_classes, MONTHEND_CLASSES_CAP);
}

uint32_t monthend_month_at(const monthend_months *months, int32_t month_day) {
    uint32_t low = 0, high = monthend_months_stored(months);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (months->months[middle].month_day < month_day) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

uint32_t monthend_class_at(const monthend_months *months, const char *eik) {
    uint32_t low = 0, high = monthend_classes_stored(months);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (memcmp(months->classes[middle].eik, eik, MONTHEND_EIK_BYTES) < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

bool monthend_class_known(const monthend_months *months, const char *eik) {
    uint32_t position = monthend_class_at(months, eik);
    if (position >= monthend_classes_stored(months)) return false;
    return memcmp(months->classes[position].eik, eik, MONTHEND_EIK_BYTES) == 0;
}

static bool same_key(const monthend_mark_row *row, const books_monthend_marked *key) {
    return row->month_day == key->month_day && row->item == key->item && row->subject == key->subject &&
           row->report == key->report;
}

uint32_t monthend_mark_at(const monthend_months *months, const books_monthend_marked *key) {
    uint32_t used = monthend_marks_stored(months);
    for (uint32_t position = 0; position < used; position++) {
        if (same_key(&months->marks[position], key)) return position;
    }
    return used;
}

const monthend_month_row *monthend_month_of(const monthend_months *months, int32_t month_day) {
    uint32_t position;
    if (months == NULL) return NULL;
    position = monthend_month_at(months, month_day);
    if (position >= monthend_months_stored(months)) return NULL;
    return months->months[position].month_day == month_day ? &months->months[position] : NULL;
}

bool monthend_month_closed(const monthend_months *months, int32_t day) {
    int32_t month_day = eutime_month_first(day);
    const monthend_month_row *month;
    if (month_day == 0) return false;
    month = monthend_month_of(months, month_day);
    return month != NULL && month->state == MONTHEND_STATE_CLOSED;
}

uint32_t monthend_closed_months(const monthend_months *months, int32_t *month_days, uint32_t cap) {
    uint32_t used = monthend_months_stored(months), count = 0;
    if (month_days == NULL) return 0;
    for (uint32_t position = 0; position < used && count < cap; position++) {
        if (months->months[position].state == MONTHEND_STATE_CLOSED) month_days[count++] = months->months[position].month_day;
    }
    return count;
}

const monthend_mark_row *monthend_mark_of(const monthend_months *months, const books_monthend_marked *key) {
    uint32_t position;
    if (months == NULL || key == NULL) return NULL;
    position = monthend_mark_at(months, key);
    if (position >= monthend_marks_stored(months)) return NULL;
    return months->marks[position].action == BOOKS_MARK_WITHDRAW ? NULL : &months->marks[position];
}

uint8_t monthend_class_of(const monthend_months *months, core_str_t eik) {
    char key[MONTHEND_EIK_BYTES];
    uint32_t position;
    if (months == NULL || eik.ptr == NULL || eik.len == 0u || eik.len > MONTHEND_EIK_BYTES) return 0;
    memset(key, 0, sizeof key);
    memcpy(key, eik.ptr, eik.len);
    position = monthend_class_at(months, key);
    if (position >= monthend_classes_stored(months)) return 0;
    if (memcmp(months->classes[position].eik, key, MONTHEND_EIK_BYTES) != 0) return 0;
    return months->classes[position].supplier_class;
}

uint8_t monthend_class_held(const monthend_months *months, core_str_t eik) {
    uint8_t class_kind = monthend_class_of(months, eik);
    return class_kind > BOOKS_CLASS_MAX ? (uint8_t)BOOKS_CLASS_NONE : class_kind;
}

bool monthend_waived(const monthend_months *months, const books_monthend_marked *key) {
    const monthend_mark_row *mark = monthend_mark_of(months, key);
    return mark != NULL && mark->action == BOOKS_MARK_WAIVE;
}

bool monthend_fiscal_waived(const monthend_months *months, int32_t month_day, uint8_t device, uint8_t kind) {
    books_monthend_marked key = {.month_day = month_day, .item = BOOKS_ITEM_FISCAL, .report = BOOKS_REPORT_BOTH};
    if (monthend_waived(months, &key)) return true;
    key.subject = device;
    if (monthend_waived(months, &key)) return true;
    key.report = kind;
    return monthend_waived(months, &key);
}
