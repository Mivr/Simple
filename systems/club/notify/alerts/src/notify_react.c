#include <string.h>

#include "systems/club/notify/alerts/src/notify_internal.h"

static void opened_from_raise(notify_opened_t *opened, const notify_raise_t *raise) {
    memset(opened, 0, sizeof *opened);
    opened->raised_utc = raise->raised_utc;
    opened->amount_cents = raise->amount_cents;
    memcpy(opened->subject, raise->subject, CLUB_ID_BYTES);
    memcpy(opened->title, raise->title, NOTIFY_TITLE_BYTES);
    opened->night = raise->night;
    opened->kind = raise->kind;
}

static void react_raise(const notify_slice_t *slice, const ev_t *input, rx_emit_t *out) {
    notify_raise_t raise;
    notify_opened_t opened;
    if (!ev_get(input, notify_row(NOTIFY_RAISE), &raise, sizeof raise)) return;
    if (!notify_raise_ok(&raise)) return;
    if (notify_raised(slice, raise.kind, raise.subject)) return;
    if (slice->n_records >= NOTIFY_CAP) return;
    opened_from_raise(&opened, &raise);
    notify_reply(out, input, NOTIFY_OPENED, &opened, sizeof opened);
}

static bool done_fields_ok(const notify_done_t *done) {
    if (done->id == 0 || done->person == 0 || done->done_utc <= 0) return false;
    return done->note_len <= NOTIFY_NOTE_MAX && notify_all_zero(done->reserved, sizeof done->reserved);
}

static void react_mark_done(const notify_slice_t *slice, const notify_notes_t *notes, const ev_t *input,
                            rx_emit_t *out) {
    notify_done_t done;
    if (!ev_get(input, notify_row(NOTIFY_MARK_DONE), &done, sizeof done)) {
        notify_refuse(out, input, 0, NOTIFY_REJECT_BAD_FIELD);
        return;
    }
    if (!done_fields_ok(&done)) {
        notify_refuse(out, input, done.id, NOTIFY_REJECT_BAD_FIELD);
    } else if (done.id > slice->n_records || done.id > NOTIFY_CAP) {
        notify_refuse(out, input, done.id, NOTIFY_REJECT_UNKNOWN);
    } else if (slice->records[done.id - 1u].state == NOTIFY_STATE_DONE) {
        return;
    } else if (done.note_len > notify_note_room(notes)) {
        notify_refuse(out, input, done.id, NOTIFY_REJECT_NOTES_FULL);
    } else {
        notify_reply(out, input, NOTIFY_DONE, &done, sizeof done);
    }
}

void notify_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    const notify_slice_t *slice;
    const notify_notes_t *notes;
    if (slices == NULL || event == NULL || out == NULL) return;
    slice = slices[0];
    notes = slices[1];
    if (slice == NULL || notes == NULL) return;
    switch (event->h.type) {
    case NOTIFY_RAISE: react_raise(slice, event, out); break;
    case NOTIFY_MARK_DONE: react_mark_done(slice, notes, event, out); break;
    case NOTIFY_PUT_NOTE: notify_react_note(slice, notes, event, out); break;
    default: break;
    }
}
