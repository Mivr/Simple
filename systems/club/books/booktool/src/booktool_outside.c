#include "systems/club/books/booktool/src/booktool_account.h"

static bool before_open(const bankbook_account_t *days, int32_t day) {
    return day < days->opened_day;
}

static bool after_close(const bankbook_account_t *days, int32_t day) {
    return days->closed_day != 0 && day > days->closed_day;
}

static int32_t statement_outside(const bankbook_statement_t *statement, const bankbook_account_t *days) {
    if (before_open(days, statement->from_day)) return statement->from_day;
    if (!after_close(days, statement->to_day)) return 0;
    return after_close(days, statement->from_day) ? statement->from_day : days->closed_day + 1;
}

static int32_t line_outside(const bankbook_line_t *line, const bankbook_account_t *days) {
    if (before_open(days, line->booked_day) || after_close(days, line->booked_day)) return line->booked_day;
    return 0;
}

static int32_t earliest(int32_t kept, int32_t found) {
    if (found == 0) return kept;
    return kept == 0 || found < kept ? found : kept;
}

static int32_t statements_outside(const bankbook_slice_t *book, const bankbook_account_t *days, bool voided) {
    int32_t first = 0;
    uint32_t number;
    for (number = 1; number <= book->n_statements && number <= BANKBOOK_STATEMENTS_CAP; number++) {
        const bankbook_statement_t *held = bankbook_statement(book, (uint16_t)number);
        if (held == NULL || held->account != days->account || (held->void_reason != 0 && !voided)) continue;
        first = earliest(first, statement_outside(held, days));
    }
    return first;
}

static int32_t lines_outside(const bankbook_slice_t *book, const bankbook_account_t *days, bool voided) {
    int32_t first = 0;
    uint32_t number;
    for (number = 1; number <= book->n_lines && number <= BANKBOOK_LINES_CAP; number++) {
        const bankbook_line_t *held = bankbook_line(book, number);
        if (held == NULL || held->account != days->account || (held->void_reason != 0 && !voided)) continue;
        first = earliest(first, line_outside(held, days));
    }
    return first;
}

int32_t booktool_first_outside(const bankbook_slice_t *book, const bankbook_account_t *days) {
    int32_t first = earliest(statements_outside(book, days, false), lines_outside(book, days, false));
    if (first != 0) return first;
    return earliest(statements_outside(book, days, true), lines_outside(book, days, true));
}
