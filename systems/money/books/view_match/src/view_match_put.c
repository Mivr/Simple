#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_match/src/view_match_glue.h"

enum { MONTH_TEXT_BYTES = 8, CODE_ROWS = 13 };

typedef struct {
    uint16_t number;
    char code[4];
} view_match_currency_row;

static const view_match_currency_row view_match_currencies[CODE_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

int32_t view_match_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_MATCH_LAST_DAY ? VIEW_MATCH_LAST_DAY : (int32_t)day;
}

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

void view_match_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_match_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_MATCH_KEY_DATE, (core_str_t){shown, length});
}

void view_match_put_month(rows *builder, int64_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(view_match_clamped_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_MATCH_KEY_DATE, (core_str_t){shown, length});
}

void view_match_put_amount(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_MATCH_KEY_AMOUNT, cents);
}

void view_match_put_code(rows *builder, uint16_t currency) {
    for (size_t row = 0; row < CODE_ROWS; row++) {
        if (view_match_currencies[row].number != currency) continue;
        rows_text(builder, VIEW_MATCH_KEY_TEXT, core_str_from_cstr(view_match_currencies[row].code));
        return;
    }
    rows_literal(builder, "currency ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, currency);
}

void view_match_put_money(rows *builder, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    view_match_put_amount(builder, cents);
    rows_literal(builder, " ");
    view_match_put_code(builder, currency);
    if (currency == VIEW_MATCH_CURRENCY_EUR) return;
    if (!euro_from_cents(cents, currency, &euro)) {
        rows_literal(builder, " (no euro value)");
        return;
    }
    rows_literal(builder, " (");
    view_match_put_amount(builder, euro);
    rows_literal(builder, " EUR)");
}

void view_match_put_euro(rows *builder, int64_t cents) {
    view_match_put_amount(builder, cents);
    rows_literal(builder, " EUR");
}

void view_match_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, value);
}

void view_match_put_count(rows *builder, uint64_t count, const view_match_noun *noun) {
    view_match_put_number(builder, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? noun->one : noun->many);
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
        view_match_put_number(builder, account);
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
