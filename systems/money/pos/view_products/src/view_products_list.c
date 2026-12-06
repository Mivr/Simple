#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static size_t view_products_limit(size_t left_after) {
    return left_after > 0u ? VIEW_PRODUCTS_TEXT_BUDGET - VIEW_PRODUCTS_CLOSING_RESERVE : VIEW_PRODUCTS_TEXT_BUDGET;
}

size_t view_products_put_lines(rows *builder, const view_products_run *run) {
    for (size_t index = run->from; index < run->count; index++) {
        rows mark = *builder;
        run->put(builder, run->subject, run->ids[index]);
        if (rows_shown(builder) > view_products_limit(run->count - index - 1u)) {
            rows_restore(builder, &mark);
            return index;
        }
    }
    return run->count;
}

void view_products_put_more(rows *builder, size_t left, size_t next, const char *tail) {
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_LINE);
    rows_literal(builder, "\n");
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, left);
    rows_literal(builder, " more not shown; offset ");
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_OFFSET, next);
    rows_literal(builder, tail);
}

void view_products_put_key_row(rows *builder, const view_products_subject *subject, uint32_t key) {
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_LINE);
    rows_literal(builder, "\n");
    view_products_put_key_line(builder, subject->menu, key);
}

static void view_products_put_head(rows *builder, const view_products_subject *subject, size_t count) {
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    words_put_count(builder, VIEW_PRODUCTS_KEY_NUMBER, count, &(words_noun){"product.", "products."});
    if (count == 0u && !items_menu_read(subject->menu)) rows_literal(builder, " The POS menu has not been read yet.");
}

void view_products_fill_list(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    const pos_answered_products *answered = held->answered;
    items_query query = {.group = answered->group, .include_retired = answered->include_retired != 0u, .search = held->text};
    size_t count = items_list(held->menu, &query, held->scratch->keys, POS_ITEMS_CAP);
    view_products_run run = {.subject = held, .put = view_products_put_key_row, .ids = held->scratch->keys,
                             .from = answered->offset, .count = count};
    size_t stop;
    view_products_put_head(builder, held, count);
    stop = view_products_put_lines(builder, &run);
    if (stop < count) {
        view_products_put_more(builder, count - stop, stop, " shows the next ones, or narrow the list with category or search.");
    }
}
