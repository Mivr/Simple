#include "systems/money/money/view_money/src/view_money_glue.h"

void view_money_fill_bad_arguments(rows *builder, const void *subject) {
    const view_money_subject *view_subject = subject;
    rows_begin(builder, VIEW_MONEY_SHAPE_TEXT);
    rows_text(builder, VIEW_MONEY_KEY_TEXT, view_subject->text);
    rows_literal(builder, "\n");
}

void view_money_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_MONEY_SHAPE_TEXT);
    rows_literal(builder, "the money data is not available.\n");
}
