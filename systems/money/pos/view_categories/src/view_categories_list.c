#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static size_t view_categories_limit(size_t left_after) {
    return left_after > 0u ? VIEW_CATEGORIES_TEXT_BUDGET - VIEW_CATEGORIES_CLOSING_RESERVE : VIEW_CATEGORIES_TEXT_BUDGET;
}

size_t view_categories_put_lines(rows *builder, const view_categories_run *run) {
    for (size_t index = run->from; index < run->count; index++) {
        rows mark = *builder;
        run->put(builder, run->subject, run->ids[index]);
        if (rows_shown(builder) > view_categories_limit(run->count - index - 1u)) {
            rows_restore(builder, &mark);
            return index;
        }
    }
    return run->count;
}

void view_categories_put_more(rows *builder, size_t left, const char *tail) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_LINE);
    rows_literal(builder, "\n");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, left);
    rows_literal(builder, tail);
}

void view_categories_put_key_row(rows *builder, const view_categories_subject *subject, uint32_t key) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_LINE);
    rows_literal(builder, "\n");
    view_categories_put_key_line(builder, subject->menu, key);
}

static void view_categories_put_listed_row(rows *builder, const view_categories_subject *subject, uint32_t group) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_LINE);
    rows_literal(builder, "\n");
    view_categories_put_group_line(builder, subject->menu, group);
}

static size_t view_categories_listed(const items_menu *menu, uint32_t *groups) {
    size_t count = items_group_list(menu, groups, POS_GROUPS_CAP);
    size_t kept = 0;
    items_category_info info;
    for (size_t index = 0; index < count; index++) {
        if (!items_category_describe(menu, groups[index], &info) || (info.flags & POS_CATEGORY_FLAG_GONE) != 0u) continue;
        groups[kept++] = groups[index];
    }
    return kept;
}

void view_categories_fill_list(rows *builder, const void *subject) {
    const view_categories_subject *held = subject;
    size_t count = view_categories_listed(held->menu, held->scratch->keys);
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_HEAD);
    words_put_count(builder, VIEW_CATEGORIES_KEY_NUMBER, count, &(words_noun){"category.", "categories."});
    if (count == 0u && !items_menu_read(held->menu)) rows_literal(builder, " The POS menu has not been read yet.");
    for (size_t index = 0; index < count; index++) view_categories_put_listed_row(builder, held, held->scratch->keys[index]);
}
