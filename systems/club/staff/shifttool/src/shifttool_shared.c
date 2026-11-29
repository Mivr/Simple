#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

const shifts_shift_t *shifttool_find_shift(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position,
                                           uint8_t slot) {
    size_t n = shifttool_view(c, ev), i;
    for (i = 0; i < n; i++) {
        if (c->ctx->view[i].position == position && c->ctx->view[i].slot == slot) return &c->ctx->view[i];
    }
    return NULL;
}

bool shifttool_refresh(shifttool_call_t *c, shifts_event_t *ev) {
    shifts_event_t now;
    if (!shifts_event(c->staff, c->cal, ev->id, &now)) return false;
    *ev = now;
    return true;
}

bool shifttool_fits(const shifttool_call_t *c) {
    return !core_buf_overflow(c->text) && core_buf_len(c->text) <= SHIFTTOOL_TEXT_BUDGET - SHIFTTOOL_TRAILER_RESERVE;
}

size_t shifttool_items(shifttool_call_t *c, size_t offset, size_t n, shifttool_item_fn fn) {
    size_t at;
    for (at = offset; at < n; at++) {
        size_t mark = core_buf_len(c->text);
        if (!fn(c, at)) break;
        if (!shifttool_fits(c)) {
            core_buf_truncate(c->text, mark);
            break;
        }
    }
    return at > offset ? at - offset : 0;
}

void shifttool_more(const shifttool_call_t *c, size_t left, const char *what, size_t next_offset) {
    if (left == 0) return;
    shifttool_put(c->text, "More not shown: ");
    core_buf_put_u64(c->text, left);
    core_buf_put_char(c->text, ' ');
    shifttool_put(c->text, what);
    shifttool_put(c->text, "; call again with offset ");
    core_buf_put_u64(c->text, next_offset);
    shifttool_line(c, ".");
}

bool shifttool_note_room(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot,
                         const shifttool_extras_t *x) {
    if (!x->note_given || x->note.len == 0 || c->staff->n_notes < SHIFTS_NOTES_CAP) return true;
    if (slot != 0 && shifts_note(c->staff, ev->id, position, slot).len != 0) return true;
    return shifttool_fail(c, "Refused: the note store is full (512 notes); clear notes with an empty note.");
}

void shifttool_note(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot,
                    const shifttool_extras_t *x) {
    shifts_note_t note;
    shifttool_outcome_t outcome;
    if (!x->note_given) return;
    memset(&note, 0, sizeof note);
    memcpy(note.event, ev->id, CLUB_ID_BYTES);
    note.position = position;
    note.slot = slot;
    memcpy(note.text, x->note.ptr, x->note.len < SHIFTS_NOTE_BYTES ? x->note.len : SHIFTS_NOTE_BYTES);
    outcome = shifttool_submit(c, SHIFTS_PUT_NOTE, &note, sizeof note);
    if (outcome == SHIFTTOOL_CHANGED) shifttool_line(c, x->note.len == 0 ? "Note cleared." : "Note set.");
    if (outcome == SHIFTTOOL_REFUSED) shifttool_put_refusal(c, "Note refused: ");
    if (outcome == SHIFTTOOL_NOT_RECORDED) shifttool_line(c, "Note not set: the change could not be recorded.");
}

static bool overlap_line(shifttool_call_t *c, size_t index) {
    const shifts_person_shift_t *x = &c->ctx->mine[index];
    shifttool_put(c->text, "Overlap: ");
    shifttool_put_who(c, x->shift.person);
    shifttool_put(c->text, " is also on ");
    shifttool_put_key(c, x->shift.position, x->shift.slot);
    core_buf_put_char(c->text, ' ');
    shifttool_put_hm(c->text, x->shift.start_utc);
    core_buf_put_char(c->text, '-');
    shifttool_put_hm(c->text, x->shift.end_utc);
    shifttool_put(c->text, " at ");
    shifttool_put_ename(c, &x->event);
    shifttool_put(c->text, " on ");
    shifttool_put_day(c->text, eutime_night(x->event.start_utc, CLUB_UTC_OFFSET_S));
    shifttool_put(c->text, " (event ");
    shifttool_put_uuid(c->text, x->event.id);
    shifttool_line(c, ").");
    return true;
}

static size_t others_only(shifttool_call_t *c, const shifts_event_t *ev, size_t n) {
    size_t kept = 0, i;
    for (i = 0; i < n && i < SHIFTS_EVENTS_CAP; i++) {
        if (memcmp(c->ctx->mine[i].event.id, ev->id, CLUB_ID_BYTES) == 0) continue;
        c->ctx->mine[kept++] = c->ctx->mine[i];
    }
    return kept;
}

void shifttool_overlaps(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot) {
    const shifts_shift_t *x = shifttool_find_shift(c, ev, position, slot);
    size_t n, shown;
    if (x == NULL || x->person == 0 || ev->state == SHIFTS_STATE_ORPHAN) return;
    n = shifts_of_person(c->staff, c->cal, x->person, x->start_utc, x->end_utc, c->ctx->mine, SHIFTS_EVENTS_CAP);
    n = others_only(c, ev, n);
    shown = shifttool_items(c, 0, n, overlap_line);
    if (shown < n) {
        shifttool_put(c->text, "More not shown: ");
        shifttool_put_count(c->text, n - shown, "overlap", "overlaps");
        shifttool_line(c, "; list_shifts with person shows them.");
    }
}
