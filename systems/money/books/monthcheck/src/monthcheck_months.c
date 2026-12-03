#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static uint32_t marks_used(const monthcheck_months *months) {
    return months->n_marks < MONTHCHECK_MARKS_CAP ? months->n_marks : MONTHCHECK_MARKS_CAP;
}

static void count_rejected(monthcheck_months *state) {
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

static uint8_t one_more(uint8_t count) {
    return count < UINT8_MAX ? (uint8_t)(count + 1u) : count;
}

const monthcheck_month *monthcheck_month_of(const monthcheck_months *months, int32_t month_day) {
    int32_t index = monthcheck_month_index(month_day);
    if (months == NULL || index < 0 || months->months[index].state == MONTHCHECK_MONTH_NONE) return NULL;
    return &months->months[index];
}

static bool same_key(const monthcheck_mark *left, const monthcheck_mark *right) {
    return left->month_day == right->month_day && left->item == right->item && left->subject == right->subject &&
           left->report == right->report;
}

static uint32_t mark_at(const monthcheck_months *months, const monthcheck_mark *key) {
    uint32_t used = marks_used(months);
    for (uint32_t position = 0; position < used; position++) {
        if (same_key(&months->marks[position], key)) return position;
    }
    return used;
}

const monthcheck_mark *monthcheck_mark_of(const monthcheck_months *months, const monthcheck_mark *key) {
    uint32_t position;
    if (months == NULL || key == NULL) return NULL;
    position = mark_at(months, key);
    if (position >= marks_used(months) || months->marks[position].action == BOOKS_MARK_WITHDRAW) return NULL;
    return &months->marks[position];
}

void monthcheck_months_on_marked(monthcheck_months *state, const ev_head *head, const books_monthend_marked *event) {
    int64_t decided_s = monthcheck_seconds(head);
    monthcheck_mark mark = {.decided_s = decided_s, .month_day = event->month_day, .item = event->item,
                            .action = event->action, .subject = event->subject, .report = event->report};
    uint32_t used = marks_used(state), position = mark_at(state, &mark);
    if (!monthcheck_mark_valid(event, decided_s)) {
        count_rejected(state);
    } else if (position < used) {
        state->marks[position] = mark;
    } else if (mark.action == BOOKS_MARK_WITHDRAW || used >= MONTHCHECK_MARKS_CAP) {
        count_rejected(state);
    } else {
        state->marks[used] = mark;
        state->n_marks = used + 1u;
    }
}

static bool same_close(const monthcheck_month *month, const books_monthend_closed *event, int64_t decided_s) {
    return month->state == MONTHCHECK_MONTH_CLOSED && month->closed_by == event->person &&
           month->closed_s == decided_s && memcmp(&month->figures, &event->figures, sizeof month->figures) == 0;
}

void monthcheck_months_on_closed(monthcheck_months *state, const ev_head *head, const books_monthend_closed *event) {
    int64_t decided_s = monthcheck_seconds(head);
    int32_t index = monthcheck_month_index(event->month_day);
    monthcheck_month *month;
    if (event->person == 0 || decided_s <= 0 || index < 0 || !monthcheck_month_valid(event->month_day, decided_s)) {
        count_rejected(state);
        return;
    }
    month = &state->months[index];
    if (same_close(month, event, decided_s)) return;
    if (month->state == MONTHCHECK_MONTH_CLOSED) {
        count_rejected(state);
        return;
    }
    month->state = MONTHCHECK_MONTH_CLOSED;
    month->closes = one_more(month->closes);
    month->closed_by = event->person;
    month->closed_s = decided_s;
    month->figures = event->figures;
}

static bool reopen_valid(const books_monthend_reopened *event, int64_t decided_s) {
    if (event->person == 0 || decided_s <= 0) return false;
    if (!monthcheck_text_valid(event->note, sizeof event->note, 1u, sizeof event->note)) return false;
    return monthcheck_month_valid(event->month_day, decided_s);
}

static bool same_reopen(const monthcheck_month *month, const books_monthend_reopened *event, int64_t decided_s) {
    return month->state == MONTHCHECK_MONTH_OPEN && month->reopened_by == event->person && month->reopened_s == decided_s;
}

void monthcheck_months_on_reopened(monthcheck_months *state, const ev_head *head,
                                   const books_monthend_reopened *event) {
    int64_t decided_s = monthcheck_seconds(head);
    int32_t index = monthcheck_month_index(event->month_day);
    monthcheck_month *month;
    if (index < 0 || !reopen_valid(event, decided_s)) {
        count_rejected(state);
        return;
    }
    month = &state->months[index];
    if (same_reopen(month, event, decided_s)) return;
    if (month->state != MONTHCHECK_MONTH_CLOSED) {
        count_rejected(state);
        return;
    }
    month->state = MONTHCHECK_MONTH_OPEN;
    month->reopens = one_more(month->reopens);
    month->reopened_by = event->person;
    month->reopened_s = decided_s;
}
