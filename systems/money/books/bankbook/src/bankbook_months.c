#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/bankbook/src/bankbook_glue.h"

static uint32_t bankbook_closed_at(const bankbook_book *book, int32_t month) {
    uint32_t used = bankbook_closed_used(book);
    for (uint32_t place = 0; place < used; place++) {
        if (book->closed_months[place] == month) return place;
    }
    return used;
}

bool bankbook_month_closed(const bankbook_book *book, int32_t day) {
    int32_t month = eutime_month_first(day);
    if (book == NULL || month == 0) return false;
    return bankbook_closed_at(book, month) < bankbook_closed_used(book);
}

int32_t bankbook_first_closed_month(const bankbook_book *book, int32_t from_day, int32_t to_day) {
    int32_t month = eutime_month_first(from_day);
    while (month != 0 && month <= to_day) {
        if (bankbook_month_closed(book, month)) return month;
        month = eutime_month_next(month);
    }
    return 0;
}

static bool bankbook_month_first(int32_t month_day) {
    return month_day != 0 && eutime_month_first(month_day) == month_day;
}

void bankbook_book_on_monthend_closed(bankbook_book *state, const ev_head *head, const books_monthend_closed *event) {
    uint32_t used = bankbook_closed_used(state);
    (void)head;
    if (!bankbook_month_first(event->month_day) || bankbook_closed_at(state, event->month_day) < used) return;
    if (used >= BANKBOOK_CLOSED_MONTHS) {
        state->n_refused = bankbook_count_up(state->n_refused);
        return;
    }
    state->closed_months[used] = event->month_day;
    state->n_closed = used + 1u;
}

void bankbook_book_on_monthend_reopened(bankbook_book *state, const ev_head *head,
                                        const books_monthend_reopened *event) {
    uint32_t used = bankbook_closed_used(state);
    uint32_t place = bankbook_closed_at(state, event->month_day);
    (void)head;
    if (!bankbook_month_first(event->month_day) || place >= used) return;
    state->closed_months[place] = state->closed_months[used - 1u];
    state->closed_months[used - 1u] = 0;
    state->n_closed = used - 1u;
}
