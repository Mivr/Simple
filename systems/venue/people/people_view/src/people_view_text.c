#include "systems/venue/people/people_view/src/people_view_glue.h"

void people_view_fill_bad_arguments(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_TEXT);
    rows_text(builder, PEOPLE_VIEW_KEY_TEXT, view_subject->text);
}

void people_view_fill_internal(rows *builder, const void *subject) {
    people_view_fill_bad_arguments(builder, subject);
}

void people_view_fill_broken(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_TEXT);
    if (view_subject->answered->call.ticket.tool == PEOPLE_TOOL_LIST) {
        rows_literal(builder, "the list of people is not available");
    } else {
        rows_literal(builder, "the change could not be recorded");
    }
}

void people_view_fill_full(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: the list of people is full (");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_CAP, PEOPLE_CAP);
    rows_literal(builder, " people, removed ones included).\n");
}

void people_view_fill_email_taken(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    uint32_t holder = view_subject->answered->holder;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: the email ");
    rows_text(builder, PEOPLE_VIEW_KEY_EMAIL, view_subject->text);
    rows_literal(builder, " already belongs to person ");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_HOLDER, holder);
    rows_literal(builder, ".\n");
    people_view_put_person(builder, view_subject->people, holder);
}

void people_view_fill_no_person(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: there is no person ");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_PERSON, view_subject->answered->person);
    rows_literal(builder, ".\n");
}

void people_view_fill_removed(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: person ");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_PERSON, view_subject->answered->person);
    rows_literal(builder, " is removed and cannot be changed.\n");
    people_view_put_person(builder, view_subject->people, view_subject->answered->person);
}

void people_view_fill_bad_name(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: the name is not valid.\n");
}

void people_view_fill_bad_email(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: the email is not valid.\n");
}

void people_view_fill_not_understood(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: the change was not understood.\n");
}
