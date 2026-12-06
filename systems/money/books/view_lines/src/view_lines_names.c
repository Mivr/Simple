#include <stdint.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

core_str_t view_lines_label_of(const books_bankbook_account_set *held) {
    size_t length = held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX;
    return (core_str_t){held->label, length};
}

uint16_t view_lines_currency_of(const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    return held == NULL ? (uint16_t)VIEW_LINES_CURRENCY_EUR : held->currency;
}

void view_lines_put_label(rows *builder, const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held != NULL) {
        rows_text(builder, VIEW_LINES_KEY_LABEL, view_lines_label_of(held));
        return;
    }
    rows_literal(builder, "account ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, account);
}
