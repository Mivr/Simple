#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_lines/src/view_lines_glue.h"

enum { MONTH_TEXT_BYTES = 8, CODE_ROWS = 13 };

typedef struct {
    uint16_t number;
    char code[4];
} view_lines_currency_row;

static const view_lines_currency_row view_lines_currencies[CODE_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

int32_t view_lines_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_LINES_LAST_DAY ? VIEW_LINES_LAST_DAY : (int32_t)day;
}

int64_t view_lines_sum(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

int64_t view_lines_sub(int64_t first, int64_t second) {
    if (second == INT64_MIN) return first < 0 ? first - second : INT64_MAX;
    return view_lines_sum(first, -second);
}

int64_t view_lines_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

void view_lines_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_lines_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_LINES_KEY_DATE, (core_str_t){shown, length});
}

void view_lines_put_month(rows *builder, int64_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(view_lines_clamped_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_LINES_KEY_DATE, (core_str_t){shown, length});
}

void view_lines_put_amount(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_LINES_KEY_AMOUNT, cents);
}

void view_lines_put_code(rows *builder, uint16_t currency) {
    for (size_t row = 0; row < CODE_ROWS; row++) {
        if (view_lines_currencies[row].number != currency) continue;
        rows_text(builder, VIEW_LINES_KEY_TEXT, core_str_from_cstr(view_lines_currencies[row].code));
        return;
    }
    rows_literal(builder, "currency ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, currency);
}

void view_lines_put_sum(rows *builder, int64_t cents, uint16_t currency) {
    view_lines_put_amount(builder, cents);
    rows_literal(builder, " ");
    view_lines_put_code(builder, currency);
}

void view_lines_put_money(rows *builder, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    view_lines_put_sum(builder, cents, currency);
    if (currency == VIEW_LINES_CURRENCY_EUR) return;
    if (!euro_from_cents(cents, currency, &euro)) {
        rows_literal(builder, " (no euro value)");
        return;
    }
    rows_literal(builder, " (");
    view_lines_put_amount(builder, euro);
    rows_literal(builder, " EUR)");
}

void view_lines_put_euro(rows *builder, int64_t cents) {
    view_lines_put_amount(builder, cents);
    rows_literal(builder, " EUR");
}

void view_lines_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, value);
}

void view_lines_put_count(rows *builder, uint64_t count, const view_lines_noun *noun) {
    view_lines_put_number(builder, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? noun->one : noun->many);
}

void view_lines_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    view_lines_put_number(builder, not_shown);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, VIEW_LINES_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}
