#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static void view_categories_put_group_row(rows *builder, const view_categories_subject *subject) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_LINE);
    rows_literal(builder, "\n");
    view_categories_put_group_line(builder, subject->menu, subject->answered->group);
}

void view_categories_fill_changed(rows *builder, const void *subject) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_HEAD);
    rows_literal(builder, "Requested; not yet on the POS.");
    view_categories_put_group_row(builder, subject);
}

void view_categories_fill_unchanged(rows *builder, const void *subject) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_HEAD);
    rows_literal(builder, "Unchanged; the category already reads so.");
    view_categories_put_group_row(builder, subject);
}

void view_categories_fill_dropped(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_HEAD);
    rows_literal(builder, "Removed; the POS had refused to add it, so it never reached the POS.");
}

void view_categories_fill_text(rows *builder, const void *subject) {
    const view_categories_subject *held = subject;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_TEXT);
    rows_text(builder, VIEW_CATEGORIES_KEY_TEXT, held->text);
}

void view_categories_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_TEXT);
    rows_literal(builder, "the catalog is not available");
}
