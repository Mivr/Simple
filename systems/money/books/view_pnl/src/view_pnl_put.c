#include <stdint.h>

#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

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
