#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

void view_cash_books_fill_bad_arguments(rows *builder, const void *subject) {
    const view_cash_books_subject *held = subject;
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_TEXT);
    rows_text(builder, VIEW_CASH_BOOKS_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_cash_books_fill_internal(rows *builder, const void *subject) {
    view_cash_books_fill_bad_arguments(builder, subject);
}

void view_cash_books_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_TEXT);
    rows_literal(builder, "the cash ledger is not available.\n");
}
