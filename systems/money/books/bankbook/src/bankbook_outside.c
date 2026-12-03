#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/bankbook/src/bankbook_part.h"

static bool bankbook_before_open(const books_bankbook_account_set *days, int32_t day) {
    return day < days->opened_day;
}

static bool bankbook_after_close(const books_bankbook_account_set *days, int32_t day) {
    return days->closed_day != 0 && day > days->closed_day;
}

static int32_t bankbook_statement_outside(const books_bankbook_statement_set *statement,
                                          const books_bankbook_account_set *days) {
    if (bankbook_before_open(days, statement->from_day)) return statement->from_day;
    if (!bankbook_after_close(days, statement->to_day)) return 0;
    if (bankbook_after_close(days, statement->from_day) || days->closed_day == INT32_MAX) return statement->from_day;
    return days->closed_day + 1;
}

static int32_t bankbook_line_outside(const books_bankbook_line_set *line, const books_bankbook_account_set *days) {
    if (bankbook_before_open(days, line->booked_day) || bankbook_after_close(days, line->booked_day)) {
        return line->booked_day;
    }
    return 0;
}

static int32_t bankbook_earliest(int32_t kept, int32_t found) {
    if (found == 0) return kept;
    return kept == 0 || found < kept ? found : kept;
}

static int32_t bankbook_statements_outside(const bankbook_book *book, const books_bankbook_account_set *days,
                                           bool voided) {
    int32_t first = 0;
    uint32_t used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_statement_set *held = &book->statements[place];
        if (held->account != days->account || (held->void_reason != 0u && !voided)) continue;
        first = bankbook_earliest(first, bankbook_statement_outside(held, days));
    }
    return first;
}

static int32_t bankbook_lines_outside(const bankbook_book *book, const books_bankbook_account_set *days, bool voided) {
    int32_t first = 0;
    uint32_t used = bankbook_lines_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_line_set *held = &book->lines[place].line;
        if (held->account != days->account || (held->void_reason != 0u && !voided)) continue;
        first = bankbook_earliest(first, bankbook_line_outside(held, days));
    }
    return first;
}

int32_t bankbook_first_outside(const bankbook_book *book, const books_bankbook_account_set *days) {
    int32_t first = bankbook_earliest(bankbook_statements_outside(book, days, false),
                                      bankbook_lines_outside(book, days, false));
    if (first != 0) return first;
    return bankbook_earliest(bankbook_statements_outside(book, days, true), bankbook_lines_outside(book, days, true));
}
