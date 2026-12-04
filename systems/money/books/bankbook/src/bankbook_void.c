#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/bankbook/src/bankbook_part.h"

static uint8_t bankbook_voiding_fields(const bankbook_voiding *voiding) {
    if (voiding->what != BOOKS_VOID_LINE && voiding->what != BOOKS_VOID_STATEMENT) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    if (voiding->reason < BOOKS_VOID_DUPLICATE || voiding->reason > BOOKS_VOID_OTHER) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    return voiding->person == 0u ? BOOKS_BANKBOOK_REJECT_BAD_FIELD : BANKBOOK_VALID;
}

static uint8_t bankbook_held_void_reason(const bankbook_book *book, const bankbook_voiding *voiding, bool *known) {
    const books_bankbook_line_set *line = NULL;
    const books_bankbook_statement_set *statement = NULL;
    if (voiding->what == BOOKS_VOID_LINE) line = bankbook_line_of(book, voiding->target);
    if (voiding->what == BOOKS_VOID_STATEMENT) statement = bankbook_statement(book, voiding->target);
    *known = line != NULL || statement != NULL;
    if (line != NULL) return line->void_reason;
    return statement != NULL ? statement->void_reason : 0u;
}

uint8_t bankbook_void_problem(const bankbook_book *book, const bankbook_voiding *voiding) {
    bool known = false;
    uint8_t problem, reason;
    if (book == NULL || voiding == NULL) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    problem = bankbook_voiding_fields(voiding);
    if (problem != BANKBOOK_VALID) return problem;
    reason = bankbook_held_void_reason(book, voiding, &known);
    if (!known) return BOOKS_BANKBOOK_REJECT_UNKNOWN;
    if (reason != 0u) return BOOKS_BANKBOOK_REJECT_VOIDED;
    return bankbook_void_day(book, voiding) != 0 ? BOOKS_BANKBOOK_REJECT_CLOSED : BANKBOOK_VALID;
}

int32_t bankbook_void_day(const bankbook_book *book, const bankbook_voiding *voiding) {
    const books_bankbook_line_set *line;
    const books_bankbook_statement_set *statement;
    int32_t month;
    if (book == NULL || voiding == NULL) return 0;
    if (voiding->what == BOOKS_VOID_LINE) {
        line = bankbook_line_of(book, voiding->target);
        return line != NULL && bankbook_month_closed(book, line->booked_day) ? line->booked_day : 0;
    }
    statement = voiding->what == BOOKS_VOID_STATEMENT ? bankbook_statement(book, voiding->target) : NULL;
    if (statement == NULL) return 0;
    month = bankbook_first_closed_month(book, statement->from_day, statement->to_day);
    return month;
}
