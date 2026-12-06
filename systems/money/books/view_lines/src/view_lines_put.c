#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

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

void view_lines_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, not_shown);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, VIEW_LINES_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}
