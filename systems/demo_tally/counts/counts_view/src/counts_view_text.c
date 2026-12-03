#include "systems/demo_tally/counts/counts_view/src/counts_view_glue.h"

static void counts_view_number_added(rows *builder, const counts_answered *answered) {
    rows_literal(builder, "Counter ");
    rows_unsigned(builder, COUNTS_VIEW_KEY_COUNTER, answered->counter);
    rows_literal(builder, " is now ");
    rows_signed(builder, COUNTS_VIEW_KEY_TOTAL, answered->total);
    rows_literal(builder, " (changed by ");
    rows_signed(builder, COUNTS_VIEW_KEY_AMOUNT, answered->amount);
    rows_literal(builder, ").\n");
}

void counts_view_fill_added(rows *builder, const void *subject) {
    const counts_view_subject *view_subject = subject;
    rows_begin(builder, COUNTS_VIEW_SHAPE_ANSWER);
    counts_view_number_added(builder, view_subject->answered);
}

void counts_view_fill_shown(rows *builder, const void *subject) {
    const counts_view_subject *view_subject = subject;
    rows_begin(builder, COUNTS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "Counter ");
    rows_unsigned(builder, COUNTS_VIEW_KEY_COUNTER, view_subject->answered->counter);
    rows_literal(builder, " is ");
    rows_signed(builder, COUNTS_VIEW_KEY_TOTAL, view_subject->answered->total);
    rows_literal(builder, ".\n");
}

void counts_view_fill_full(rows *builder, const void *subject) {
    const counts_view_subject *view_subject = subject;
    rows_begin(builder, COUNTS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "Refused: counter ");
    rows_unsigned(builder, COUNTS_VIEW_KEY_COUNTER, view_subject->answered->counter);
    rows_literal(builder, " is ");
    rows_signed(builder, COUNTS_VIEW_KEY_TOTAL, view_subject->answered->total);
    rows_literal(builder, "; adding ");
    rows_signed(builder, COUNTS_VIEW_KEY_AMOUNT, view_subject->answered->amount);
    rows_literal(builder, " would leave -5000 to 5000.\n");
}

void counts_view_fill_bad_arguments(rows *builder, const void *subject) {
    const counts_view_subject *view_subject = subject;
    rows_begin(builder, COUNTS_VIEW_SHAPE_ANSWER);
    rows_text(builder, COUNTS_VIEW_KEY_TEXT, view_subject->text);
}

void counts_view_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, COUNTS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "Refused: the counter could not be read or changed.\n");
}
