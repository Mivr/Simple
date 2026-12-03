#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthend/src/monthend_glue.h"

static const monthend_mark_row *stored_mark(const monthend_months *months, const books_monthend_marked *key) {
    uint32_t position = monthend_mark_at(months, key);
    return position < monthend_marks_stored(months) ? &months->marks[position] : NULL;
}

static bool live(const monthend_mark_row *stored) {
    return stored != NULL && stored->action != BOOKS_MARK_WITHDRAW;
}

static uint8_t month_state_problem(const monthend_months *months, const books_monthend_marked *mark) {
    bool closed = monthend_month_closed(months, mark->month_day);
    if (mark->item == BOOKS_ITEM_PACKAGE_SENT) return closed ? MONTHEND_EMIT : BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    return closed ? BOOKS_MONTHEND_REJECT_CLOSED : MONTHEND_EMIT;
}

static bool already_held(const monthend_mark_row *stored, const books_monthend_marked *mark) {
    if (!live(stored) || stored->action != mark->action) return false;
    return memcmp(stored->note, mark->note, sizeof mark->note) == 0;
}

uint8_t monthend_mark_check(const monthend_months *months, const books_monthend_marked *mark, int64_t seconds) {
    const monthend_mark_row *stored;
    uint8_t problem;
    if (months == NULL || mark == NULL) return MONTHEND_UNCHECKED;
    stored = stored_mark(months, mark);
    problem = monthend_mark_problem(mark, seconds);
    if (problem == MONTHEND_EMIT) problem = month_state_problem(months, mark);
    if (problem != MONTHEND_EMIT) return problem;
    if (mark->action == BOOKS_MARK_WITHDRAW && !live(stored)) return BOOKS_MONTHEND_REJECT_NOT_MARKED;
    if (stored == NULL && monthend_marks_stored(months) >= MONTHEND_MARKS_CAP) return BOOKS_MONTHEND_REJECT_FULL;
    return already_held(stored, mark) ? MONTHEND_SAME : MONTHEND_EMIT;
}

uint8_t monthend_close_check(const monthend_months *months, const books_monthend_closed *closing, int64_t seconds) {
    const monthend_month_row *month;
    uint8_t problem;
    if (months == NULL || closing == NULL) return MONTHEND_UNCHECKED;
    problem = monthend_close_problem(closing, seconds);
    if (problem != MONTHEND_EMIT) return problem;
    month = monthend_month_of(months, closing->month_day);
    if (month != NULL && month->state == MONTHEND_STATE_CLOSED) return BOOKS_MONTHEND_REJECT_ALREADY;
    if (!monthend_close_in_time(closing->month_day, seconds)) return BOOKS_MONTHEND_REJECT_TOO_EARLY;
    if (month == NULL && monthend_months_stored(months) >= MONTHEND_MONTHS_CAP) return BOOKS_MONTHEND_REJECT_FULL;
    return MONTHEND_EMIT;
}

uint8_t monthend_reopen_check(const monthend_months *months, const books_monthend_reopened *reopen, int64_t seconds) {
    uint8_t problem;
    if (months == NULL || reopen == NULL) return MONTHEND_UNCHECKED;
    problem = monthend_reopen_problem(reopen, seconds);
    if (problem != MONTHEND_EMIT) return problem;
    return monthend_month_closed(months, reopen->month_day) ? MONTHEND_EMIT : BOOKS_MONTHEND_REJECT_NOT_CLOSED;
}

uint8_t monthend_class_check(const monthend_months *months, const books_monthend_class_set *entry) {
    core_str_t eik;
    if (months == NULL || entry == NULL) return MONTHEND_UNCHECKED;
    if (!monthend_class_valid(entry)) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    eik.ptr = entry->eik;
    eik.len = monthend_text_length(entry->eik, sizeof entry->eik);
    if (monthend_class_of(months, eik) == entry->supplier_class) return MONTHEND_SAME;
    if (!monthend_class_known(months, entry->eik) && monthend_classes_stored(months) >= MONTHEND_CLASSES_CAP) {
        return BOOKS_MONTHEND_REJECT_FULL;
    }
    return MONTHEND_EMIT;
}

books_monthend_rejected monthend_rejected_of(uint16_t request, int32_t month_day, uint8_t reason, uint8_t item) {
    books_monthend_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.month_day = month_day;
    rejected.request = request;
    rejected.reason = reason;
    rejected.item = item;
    return rejected;
}
