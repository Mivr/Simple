#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthend/src/monthend_internal.h"

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t monthend_months_used(const monthend_slice_t *slice) {
    return clamp(slice->n_months, MONTHEND_MONTHS_CAP);
}

uint32_t monthend_marks_used(const monthend_slice_t *slice) {
    return clamp(slice->n_marks, MONTHEND_MARKS_CAP);
}

uint32_t monthend_classes_used(const monthend_slice_t *slice) {
    return clamp(slice->n_classes, MONTHEND_CLASSES_CAP);
}

uint32_t monthend_month_at(const monthend_slice_t *slice, int32_t month_day) {
    uint32_t low = 0, high = monthend_months_used(slice);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (slice->months[middle].month_day < month_day) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

uint32_t monthend_class_at(const monthend_slice_t *slice, const char eik[MONTHEND_EIK_BYTES]) {
    uint32_t low = 0, high = monthend_classes_used(slice);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (memcmp(slice->classes[middle].eik, eik, MONTHEND_EIK_BYTES) < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

bool monthend_same_mark_key(const monthend_mark_t *left, const monthend_mark_t *right) {
    return left->month_day == right->month_day && left->item == right->item && left->subject == right->subject &&
           left->report == right->report;
}

uint32_t monthend_mark_at(const monthend_slice_t *slice, const monthend_mark_t *key) {
    uint32_t used = monthend_marks_used(slice), position;
    for (position = 0; position < used; position++) {
        if (monthend_same_mark_key(&slice->marks[position], key)) return position;
    }
    return used;
}

const monthend_month_t *monthend_month(const monthend_slice_t *slice, int32_t month_day) {
    uint32_t position;
    if (slice == NULL) return NULL;
    position = monthend_month_at(slice, month_day);
    if (position >= monthend_months_used(slice)) return NULL;
    return slice->months[position].month_day == month_day ? &slice->months[position] : NULL;
}

bool monthend_month_closed(const monthend_slice_t *slice, int32_t day) {
    int32_t month_day = eutime_month_first(day);
    const monthend_month_t *month;
    if (month_day == 0) return false;
    month = monthend_month(slice, month_day);
    return month != NULL && month->state == MONTHEND_STATE_CLOSED;
}

const monthend_mark_t *monthend_mark(const monthend_slice_t *slice, int32_t month_day, uint8_t item, uint8_t subject,
                                     uint8_t report) {
    monthend_mark_t key;
    uint32_t position;
    if (slice == NULL) return NULL;
    memset(&key, 0, sizeof key);
    key.month_day = month_day;
    key.item = item;
    key.subject = subject;
    key.report = report;
    position = monthend_mark_at(slice, &key);
    if (position >= monthend_marks_used(slice)) return NULL;
    return slice->marks[position].action == MONTHEND_WITHDRAW ? NULL : &slice->marks[position];
}

uint8_t monthend_class(const monthend_slice_t *slice, core_str_t eik) {
    char key[MONTHEND_EIK_BYTES];
    uint32_t position;
    if (slice == NULL || eik.ptr == NULL || eik.len == 0 || eik.len > MONTHEND_EIK_BYTES) return 0;
    memset(key, 0, sizeof key);
    memcpy(key, eik.ptr, eik.len);
    position = monthend_class_at(slice, key);
    if (position >= monthend_classes_used(slice)) return 0;
    if (memcmp(slice->classes[position].eik, key, MONTHEND_EIK_BYTES) != 0) return 0;
    return slice->classes[position].class;
}
