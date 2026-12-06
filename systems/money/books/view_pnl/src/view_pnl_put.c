#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

enum { MONTH_TEXT_BYTES = 8 };

int32_t view_pnl_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_PNL_LAST_DAY ? VIEW_PNL_LAST_DAY : (int32_t)day;
}

int64_t view_pnl_sum(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

int64_t view_pnl_negate(int64_t value) {
    return value == INT64_MIN ? INT64_MAX : -value;
}

int64_t view_pnl_sub(int64_t first, int64_t second) {
    return view_pnl_sum(first, view_pnl_negate(second));
}

int64_t view_pnl_magnitude(int64_t value) {
    return value < 0 ? view_pnl_negate(value) : value;
}

void view_pnl_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_pnl_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_PNL_KEY_DATE, (core_str_t){shown, length});
}

void view_pnl_put_month(rows *builder, int64_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(view_pnl_clamped_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_PNL_KEY_DATE, (core_str_t){shown, length});
}

void view_pnl_put_amount(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_PNL_KEY_AMOUNT, cents);
}

void view_pnl_put_euro(rows *builder, int64_t cents) {
    view_pnl_put_amount(builder, cents);
    rows_literal(builder, " EUR");
}

void view_pnl_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_PNL_KEY_NUMBER, value);
}

void view_pnl_put_count(rows *builder, uint64_t count, const view_pnl_noun *noun) {
    view_pnl_put_number(builder, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? noun->one : noun->many);
}

void view_pnl_put_figure(rows *builder, int64_t cents, bool applies) {
    if (applies) {
        rows_cents_right(builder, VIEW_PNL_KEY_AMOUNT, cents, rows_column(builder) + VIEW_PNL_FIGURE_COLUMN);
        return;
    }
    rows_pad_to(builder, rows_column(builder) + VIEW_PNL_FIGURE_COLUMN - 1u);
    rows_literal(builder, "-");
}

void view_pnl_fill_text(rows *builder, const void *subject) {
    const view_pnl_subject *held = subject;
    rows_begin(builder, VIEW_PNL_SHAPE_TEXT);
    rows_text(builder, VIEW_PNL_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_pnl_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_PNL_SHAPE_TEXT);
    rows_literal(builder, "the month-end tools are not available.\n");
}
