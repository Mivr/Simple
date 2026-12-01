#include <string.h>

#include "systems/club/books/monthend/src/monthend_internal.h"

void monthend_count_rejected(monthend_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static uint8_t one_more(uint8_t count) {
    return count < UINT8_MAX ? (uint8_t)(count + 1u) : count;
}

static monthend_month_t *found_month(monthend_slice_t *slice, int32_t month_day) {
    uint32_t position = monthend_month_at(slice, month_day);
    if (position >= monthend_months_used(slice)) return NULL;
    return slice->months[position].month_day == month_day ? &slice->months[position] : NULL;
}

static monthend_month_t *new_month(monthend_slice_t *slice, int32_t month_day) {
    uint32_t used = monthend_months_used(slice);
    uint32_t position = monthend_month_at(slice, month_day);
    monthend_month_t *row;
    if (used >= MONTHEND_MONTHS_CAP) return NULL;
    row = &slice->months[position];
    memmove(row + 1, row, (size_t)(used - position) * sizeof *row);
    memset(row, 0, sizeof *row);
    row->month_day = month_day;
    row->state = MONTHEND_STATE_OPEN;
    slice->n_months = used + 1u;
    return row;
}

static monthend_month_t *month_row(monthend_slice_t *slice, int32_t month_day) {
    monthend_month_t *month = found_month(slice, month_day);
    return month != NULL ? month : new_month(slice, month_day);
}

static bool same_close(const monthend_month_t *month, const monthend_close_t *closing) {
    return month->state == MONTHEND_STATE_CLOSED && month->closed_by == closing->person &&
           month->closed_utc == closing->decided_utc &&
           memcmp(&month->figures, &closing->figures, sizeof month->figures) == 0;
}

static void fold_closed(monthend_slice_t *slice, const ev_t *event) {
    monthend_close_t closing;
    monthend_month_t *month;
    if (!ev_get(event, monthend_row(MONTHEND_CLOSED), &closing, sizeof closing) ||
        monthend_close_problem(&closing) != MONTHEND_VALID) {
        monthend_count_rejected(slice);
        return;
    }
    month = month_row(slice, closing.month_day);
    if (month != NULL && same_close(month, &closing)) return;
    if (month == NULL || month->state == MONTHEND_STATE_CLOSED) {
        monthend_count_rejected(slice);
        return;
    }
    month->state = MONTHEND_STATE_CLOSED;
    month->closes = one_more(month->closes);
    month->closed_by = closing.person;
    month->closed_utc = closing.decided_utc;
    month->figures = closing.figures;
}

static bool same_reopen(const monthend_month_t *month, const monthend_reopen_t *reopen) {
    return month->state == MONTHEND_STATE_OPEN && month->reopened_by == reopen->person &&
           month->reopened_utc == reopen->decided_utc;
}

static void fold_reopened(monthend_slice_t *slice, const ev_t *event) {
    monthend_reopen_t reopen;
    monthend_month_t *month;
    if (!ev_get(event, monthend_row(MONTHEND_REOPENED), &reopen, sizeof reopen) ||
        monthend_reopen_problem(&reopen) != MONTHEND_VALID) {
        monthend_count_rejected(slice);
        return;
    }
    month = found_month(slice, reopen.month_day);
    if (month != NULL && same_reopen(month, &reopen)) return;
    if (month == NULL || month->state != MONTHEND_STATE_CLOSED) {
        monthend_count_rejected(slice);
        return;
    }
    month->state = MONTHEND_STATE_OPEN;
    month->reopens = one_more(month->reopens);
    month->reopened_by = reopen.person;
    month->reopened_utc = reopen.decided_utc;
}

void monthend_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case MONTHEND_MARKED: monthend_fold_mark(slice, event); break;
    case MONTHEND_CLOSED: fold_closed(slice, event); break;
    case MONTHEND_REOPENED: fold_reopened(slice, event); break;
    case MONTHEND_CLASS_SET: monthend_fold_class(slice, event); break;
    case MONTHEND_REJECTED: monthend_count_rejected(slice); break;
    default: break;
    }
}
