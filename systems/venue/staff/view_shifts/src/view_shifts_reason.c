#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static const char *const view_shifts_plain[STAFF_SHIFT_REASON_LAST + 1] = {
    [STAFF_SHIFT_REASON_FULL_POSITIONS] = "there are 32 positions already; change one with set_position and its id.",
    [STAFF_SHIFT_REASON_FULL_SERIES] = "64 series have default shifts already; clear one with an empty list.",
    [STAFF_SHIFT_REASON_FULL_EVENTS] = "the shift store is full (704 events).",
    [STAFF_SHIFT_REASON_FULL_EVENT] = "this event has 16 shifts already.",
    [STAFF_SHIFT_REASON_FULL_NOTES] = "the note store is full (512 notes); clear notes with an empty note.",
    [STAFF_SHIFT_REASON_NO_EVENT] = "the event is not in the calendar.",
    [STAFF_SHIFT_REASON_NO_SERIES] = "the series is not in the calendar.",
    [STAFF_SHIFT_REASON_BAD_TIME] = "the shift must end after it starts and lie within a day of the event.",
    [STAFF_SHIFT_REASON_BAD_PAY] = "pay must be from 0 to 1000000 cents.",
    [STAFF_SHIFT_REASON_BAD_TEXT] = "the text is not allowed.",
    [STAFF_SHIFT_REASON_NAME_TAKEN] = "a position with that name exists already.",
    [STAFF_SHIFT_REASON_BAD_DEFAULTS] = "a default set holds at most 12 shifts in 12 lines.",
};

_Static_assert(SHIFTS_POSITIONS_CAP == 32 && SHIFTS_SERIES_CAP == 64 && SHIFTS_PER_EVENT == 16,
               "the refusal lines name the capacities");
_Static_assert(SHIFTS_NOTES_CAP == 512 && SHIFTS_PAY_MAX_CENTS == 1000000 && SHIFTS_DEFAULT_SHIFTS_CAP == 12,
               "the refusal lines name the capacities");
_Static_assert(SHIFTS_EVENTS_CAP == 704, "the refusal lines and the warning name 704 events");

static void view_shifts_put_taken(rows *builder, const view_shifts_subject *subject, const view_shifts_refusal *refusal) {
    if (refusal->remove != 0u) {
        view_shifts_put_who(builder, subject, refusal->person);
        rows_literal(builder, " is on ");
        view_shifts_put_key(builder, subject, refusal->position, refusal->slot);
        rows_literal(builder, "; unassign it first.");
        return;
    }
    view_shifts_put_key(builder, subject, refusal->position, refusal->slot);
    rows_literal(builder, " is taken by ");
    view_shifts_put_who(builder, subject, refusal->person);
    rows_literal(builder, "; unassign it first.");
}

static bool view_shifts_put_named(rows *builder, const view_shifts_subject *subject, const view_shifts_refusal *refusal) {
    if (refusal->reason == STAFF_SHIFT_REASON_NO_POSITION) {
        rows_literal(builder, "position ");
        rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, refusal->position);
        rows_literal(builder, " does not exist.");
    } else if (refusal->reason == STAFF_SHIFT_REASON_NO_SHIFT) {
        rows_literal(builder, "this event has no ");
        view_shifts_put_key(builder, subject, refusal->position, refusal->slot);
        rows_literal(builder, ".");
    } else if (refusal->reason == STAFF_SHIFT_REASON_NO_PERSON) {
        rows_literal(builder, "person #");
        rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, refusal->person);
        rows_literal(builder, " is unknown or not active.");
    } else {
        return false;
    }
    return true;
}

static bool view_shifts_put_held(rows *builder, const view_shifts_subject *subject, const view_shifts_refusal *refusal) {
    if (refusal->reason == STAFF_SHIFT_REASON_TWICE) {
        view_shifts_put_who(builder, subject, refusal->person);
        rows_literal(builder, " is already on ");
        view_shifts_put_key(builder, subject, refusal->position, refusal->slot);
        rows_literal(builder, " of this event.");
    } else if (refusal->reason == STAFF_SHIFT_REASON_TAKEN) {
        view_shifts_put_taken(builder, subject, refusal);
    } else {
        return false;
    }
    return true;
}

void view_shifts_put_reason(rows *builder, const view_shifts_subject *subject, const view_shifts_refusal *refusal) {
    const char *plain = NULL;
    if (view_shifts_put_named(builder, subject, refusal) || view_shifts_put_held(builder, subject, refusal)) return;
    if (refusal->reason < sizeof view_shifts_plain / sizeof view_shifts_plain[0]) plain = view_shifts_plain[refusal->reason];
    rows_literal(builder, plain != NULL ? plain : "the command was malformed.");
}

static view_shifts_refusal view_shifts_refusal_of(const staff_answered_shifts *event, uint8_t reason) {
    view_shifts_refusal refusal = {.person = event->person, .reason = reason, .position = event->position,
                                   .slot = event->slot,
                                   .remove = event->call.ticket.tool == STAFF_TOOL_REMOVE_SHIFT ? 1u : 0u};
    return refusal;
}

void view_shifts_fill_refused(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    view_shifts_refusal refusal = view_shifts_refusal_of(view_subject->answered, view_subject->answered->reason);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "Refused: ");
    view_shifts_put_reason(builder, view_subject, &refusal);
    rows_literal(builder, "\n");
}

void view_shifts_put_note_line(rows *builder, const view_shifts_subject *subject) {
    const staff_answered_shifts *event = subject->answered;
    view_shifts_refusal refusal = view_shifts_refusal_of(event, event->note_reason);
    refusal.person = 0;
    refusal.remove = 0;
    if (event->note_outcome == STAFF_NOTE_NONE || event->note_outcome == STAFF_NOTE_UNCHANGED) return;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    if (event->note_outcome == STAFF_NOTE_SET) rows_literal(builder, "Note set.\n");
    if (event->note_outcome == STAFF_NOTE_CLEARED) rows_literal(builder, "Note cleared.\n");
    if (event->note_outcome > STAFF_NOTE_LAST) rows_literal(builder, "Note not set: the change could not be recorded.\n");
    if (event->note_outcome != STAFF_NOTE_REFUSED) return;
    rows_literal(builder, "Note refused: ");
    view_shifts_put_reason(builder, subject, &refusal);
    rows_literal(builder, "\n");
}

void view_shifts_fill_bad_arguments(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_TEXT);
    rows_text_masked(builder, VIEW_SHIFTS_KEY_TEXT, view_subject->text, ROWS_MASK_QUESTION);
    rows_literal(builder, "\n");
}

static bool view_shifts_reads_only(uint16_t tool) {
    return tool == STAFF_TOOL_LIST_SHIFTS || tool == STAFF_TOOL_MY_SHIFTS || tool == STAFF_TOOL_LIST_DEFAULT_SHIFTS ||
           tool == STAFF_TOOL_LIST_POSITIONS || tool >= VIEW_SHIFTS_TOOLS;
}

void view_shifts_fill_broken(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_TEXT);
    if (view_shifts_reads_only(view_subject->answered->call.ticket.tool)) {
        rows_literal(builder, "the staff data is not available\n");
    } else {
        rows_literal(builder, "the change could not be recorded\n");
    }
}
