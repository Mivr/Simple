#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

void calendar_view_fill_bad_arguments(rows *builder, const void *subject) {
    const calendar_view_subject *view_subject = subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_TEXT);
    rows_text(builder, CALENDAR_VIEW_KEY_TEXT, view_subject->text);
}

void calendar_view_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_TEXT);
    rows_literal(builder, "the calendar is not available");
}

void calendar_view_fill_invalid(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_TEXT);
    rows_literal(builder, "the calendar holds text that is not valid UTF-8");
}
