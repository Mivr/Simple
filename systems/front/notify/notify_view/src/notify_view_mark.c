#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

void notify_view_fill_done(rows *builder, const void *subject) {
    const notify_view_subject *view_subject = subject;
    const notify_answered *event = view_subject->answered;
    bool saved = event->note_given == 0u || alerts_note(view_subject->list, event->notification).len > 0;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_TEXT);
    rows_literal(builder, "Done: notification ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NOTIFICATION, event->notification);
    rows_literal(builder, saved ? ".\n" : "; the note was not saved completely.\n");
    notify_view_put_line(builder, view_subject, event->notification);
    notify_view_put_open_left(builder, view_subject->list);
}

void notify_view_fill_unchanged(rows *builder, const void *subject) {
    const notify_view_subject *view_subject = subject;
    const notify_answered *event = view_subject->answered;
    const alerts_record *record = alerts_get(view_subject->list, event->notification);
    rows_begin(builder, NOTIFY_VIEW_SHAPE_TEXT);
    rows_literal(builder, "Unchanged: notification ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NOTIFICATION, event->notification);
    rows_literal(builder, " was already done by ");
    notify_view_put_person(builder, view_subject->people, record->done_by);
    rows_literal(builder, " ");
    notify_view_put_time(builder, record->done_utc);
    rows_literal(builder, ".\n");
    notify_view_put_line(builder, view_subject, event->notification);
    if (event->note_given != 0u) rows_literal(builder, "The note was not saved: a done notification keeps what it has.\n");
    notify_view_put_open_left(builder, view_subject->list);
}

void notify_view_fill_refused(rows *builder, const void *subject) {
    const notify_view_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->reason;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_TEXT);
    if (reason == NOTIFY_REJECT_NOTES_FULL) {
        rows_literal(builder, "Refused: there is no room left for notes (");
        rows_unsigned(builder, NOTIFY_VIEW_KEY_ROOM, alerts_note_room(view_subject->list));
        rows_literal(builder, " bytes free); mark it done without a note or with a shorter one. Nothing changed.\n");
        return;
    }
    rows_literal(builder, "Refused: the change is not valid (reason ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NUMBER, reason);
    rows_literal(builder, "); nothing changed.\n");
}
