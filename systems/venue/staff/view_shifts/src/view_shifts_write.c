#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static void view_shifts_finish(rows *builder, const view_shifts_subject *subject, shifts_place place, bool overlaps) {
    shifts_event event = view_shifts_event_named(subject, subject->answered->event);
    view_shifts_put_block(builder, subject, &event);
    if (overlaps) view_shifts_put_overlaps(builder, subject, &event, place);
    view_shifts_put_warning(builder, subject);
}

static shifts_place view_shifts_place_of(const staff_answered_shifts *event) {
    return (shifts_place){.position = event->position, .slot = event->slot};
}

void view_shifts_fill_assign(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    bool changed = event->outcome == STAFF_OUTCOME_CHANGED;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, changed ? "Assigned " : "Unchanged: ");
    view_shifts_put_who(builder, view_subject, event->person);
    rows_literal(builder, changed ? " to " : " is already on ");
    view_shifts_put_key(builder, view_subject, event->position, event->slot);
    rows_literal(builder, ".\n");
    view_shifts_put_note_line(builder, view_subject);
    view_shifts_finish(builder, view_subject, view_shifts_place_of(event), event->slot != 0u);
}

void view_shifts_fill_unassign(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    if (event->outcome == STAFF_OUTCOME_CHANGED) {
        rows_literal(builder, "Unassigned ");
        view_shifts_put_who(builder, view_subject, event->person);
        rows_literal(builder, " from ");
        view_shifts_put_key(builder, view_subject, event->position, event->slot);
        rows_literal(builder, ".\n");
    } else {
        rows_literal(builder, "Unchanged: ");
        view_shifts_put_key(builder, view_subject, event->position, event->slot);
        rows_literal(builder, " was already open.\n");
    }
    view_shifts_finish(builder, view_subject, view_shifts_place_of(event), false);
}

void view_shifts_fill_add(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "Added ");
    view_shifts_put_key(builder, view_subject, event->position, event->slot);
    rows_literal(builder, ".\n");
    view_shifts_put_note_line(builder, view_subject);
    view_shifts_finish(builder, view_subject, view_shifts_place_of(event), event->person != 0u);
}

void view_shifts_fill_remove(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "Removed ");
    view_shifts_put_key(builder, view_subject, event->position, event->slot);
    rows_literal(builder, ".\n");
    view_shifts_finish(builder, view_subject, view_shifts_place_of(event), false);
}
