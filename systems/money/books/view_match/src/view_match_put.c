#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

int64_t view_match_sum(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

int64_t view_match_sub(int64_t first, int64_t second) {
    if (second == INT64_MIN) return first < 0 ? first - second : INT64_MAX;
    return view_match_sum(first, -second);
}

int64_t view_match_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

uint16_t view_match_currency_of(const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    return held == NULL ? (uint16_t)VIEW_MATCH_CURRENCY_EUR : held->currency;
}

void view_match_put_label(rows *builder, const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    size_t length;
    if (held == NULL) {
        rows_literal(builder, "account ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, account);
        return;
    }
    length = held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX;
    rows_text(builder, VIEW_MATCH_KEY_LABEL, (core_str_t){held->label, length});
}

void view_match_put_of_label(rows *builder, const bankbook_book *book, uint8_t account) {
    if (account == 0u) return;
    rows_literal(builder, " of ");
    view_match_put_label(builder, book, account);
}
