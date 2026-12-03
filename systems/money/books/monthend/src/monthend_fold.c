#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthend/src/monthend_glue.h"

void monthend_count_rejected(monthend_months *months) {
    if (months->n_rejected < UINT32_MAX) months->n_rejected++;
}

static uint8_t one_more(uint8_t count) {
    return count < UINT8_MAX ? (uint8_t)(count + 1u) : count;
}

static monthend_month_row *found_month(monthend_months *months, int32_t month_day) {
    uint32_t position = monthend_month_at(months, month_day);
    if (position >= monthend_months_stored(months)) return NULL;
    return months->months[position].month_day == month_day ? &months->months[position] : NULL;
}

static monthend_month_row *new_month(monthend_months *months, int32_t month_day) {
    uint32_t used = monthend_months_stored(months);
    uint32_t position = monthend_month_at(months, month_day);
    monthend_month_row *row;
    if (used >= MONTHEND_MONTHS_CAP) return NULL;
    row = &months->months[position];
    memmove(row + 1, row, (size_t)(used - position) * sizeof *row);
    memset(row, 0, sizeof *row);
    row->month_day = month_day;
    row->state = MONTHEND_STATE_OPEN;
    months->n_months = used + 1u;
    return row;
}

static bool same_close(const monthend_month_row *month, const books_monthend_closed *closing, int64_t seconds) {
    return month->state == MONTHEND_STATE_CLOSED && month->closed_by == closing->person && month->closed_utc == seconds &&
           memcmp(&month->figures, &closing->figures, sizeof month->figures) == 0;
}

void monthend_months_on_closed(monthend_months *months, const ev_head *head, const books_monthend_closed *event) {
    int64_t seconds = monthend_seconds(head);
    monthend_month_row *month;
    if (monthend_close_problem(event, seconds) != MONTHEND_EMIT) {
        monthend_count_rejected(months);
        return;
    }
    month = found_month(months, event->month_day);
    if (month != NULL && same_close(month, event, seconds)) return;
    if (month == NULL) month = new_month(months, event->month_day);
    if (month == NULL || month->state == MONTHEND_STATE_CLOSED) {
        monthend_count_rejected(months);
        return;
    }
    month->state = MONTHEND_STATE_CLOSED;
    month->closes = one_more(month->closes);
    month->closed_by = event->person;
    month->closed_utc = seconds;
    month->figures = event->figures;
}

static bool same_reopen(const monthend_month_row *month, const books_monthend_reopened *reopen, int64_t seconds) {
    return month->state == MONTHEND_STATE_OPEN && month->reopened_by == reopen->person && month->reopened_utc == seconds;
}

void monthend_months_on_reopened(monthend_months *months, const ev_head *head, const books_monthend_reopened *event) {
    int64_t seconds = monthend_seconds(head);
    monthend_month_row *month;
    if (monthend_reopen_problem(event, seconds) != MONTHEND_EMIT) {
        monthend_count_rejected(months);
        return;
    }
    month = found_month(months, event->month_day);
    if (month != NULL && same_reopen(month, event, seconds)) return;
    if (month == NULL || month->state != MONTHEND_STATE_CLOSED) {
        monthend_count_rejected(months);
        return;
    }
    month->state = MONTHEND_STATE_OPEN;
    month->reopens = one_more(month->reopens);
    month->reopened_by = event->person;
    month->reopened_utc = seconds;
}

void monthend_months_on_marked(monthend_months *months, const ev_head *head, const books_monthend_marked *event) {
    monthend_fold_mark(months, event, monthend_seconds(head));
}

void monthend_months_on_class_set(monthend_months *months, const ev_head *head, const books_monthend_class_set *event) {
    (void)head;
    monthend_fold_class(months, event);
}

void monthend_months_on_rejected(monthend_months *months, const ev_head *head, const books_monthend_rejected *event) {
    (void)head;
    (void)event;
    monthend_count_rejected(months);
}
