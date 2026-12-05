#include "systems/money/bank/view_card/src/view_card_glue.h"

void view_card_fill_bad_arguments(rows *builder, const void *subject) {
    const view_card_subject *held = subject;
    rows_begin(builder, VIEW_CARD_SHAPE_TEXT);
    rows_text(builder, VIEW_CARD_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_card_fill_internal(rows *builder, const void *subject) {
    view_card_fill_bad_arguments(builder, subject);
}

void view_card_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_CARD_SHAPE_TEXT);
    rows_literal(builder, "the bank tools are not available.\n");
}
