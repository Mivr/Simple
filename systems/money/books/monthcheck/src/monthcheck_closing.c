#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static uint8_t list_problem(const monthcheck_list *list, books_answered *answered) {
    bool before_books = true;
    for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) {
        uint8_t state = list->items[index].state;
        before_books = before_books && state == MONTHCHECK_BEFORE_BOOKS;
        if (index + 1u < MONTHCHECK_ITEMS && state != MONTHCHECK_DONE && state != MONTHCHECK_WAIVED) {
            answered->not_ready = (uint16_t)(answered->not_ready | (1u << index));
        }
    }
    if (!before_books) return answered->not_ready != 0u ? BOOKS_MONTHEND_REJECT_NOT_MARKED : MONTHEND_EMIT;
    answered->not_ready = 0;
    return BOOKS_MONTHEND_REJECT_BAD_MONTH;
}

uint8_t monthcheck_close_decide(const monthcheck_closing *closing, books_monthend_closed *closed,
                                books_answered *answered) {
    monthcheck_list list;
    int32_t today = eutime_local_day(closing->seconds, MONTHCHECK_UTC_OFFSET_S);
    uint8_t problem = monthend_close_check(closing->inputs.months, closed, closing->seconds);
    uint8_t first;
    if (closing->event->reserved != 0u) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (problem == BOOKS_MONTHEND_REJECT_BAD_FIELD || problem == BOOKS_MONTHEND_REJECT_BAD_MONTH ||
        problem == BOOKS_MONTHEND_REJECT_ALREADY) {
        return problem;
    }
    if (!monthcheck_check(&closing->inputs, closed->month_day, today, &list)) return MONTHEND_UNCHECKED;
    answered->ready_day = list.close_from_day;
    first = list_problem(&list, answered);
    if (first != MONTHEND_EMIT) return first;
    if (problem != MONTHEND_EMIT) return problem;
    return monthcheck_figures(&closing->inputs, closed->month_day, &closed->figures) ? MONTHEND_EMIT
                                                                                     : MONTHEND_UNCHECKED;
}

