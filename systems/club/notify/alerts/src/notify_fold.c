#include <string.h>

#include "systems/club/notify/alerts/src/notify_internal.h"

static bool opened_is_ignored(const notify_slice_t *slice, const notify_opened_t *opened) {
    if (slice->n_records >= NOTIFY_CAP || opened->reserved != 0) return true;
    return notify_index_find(slice, opened->kind, opened->subject) != 0;
}

static void record_fill(notify_record_t *record, const notify_opened_t *opened) {
    memset(record, 0, sizeof *record);
    record->raised_utc = opened->raised_utc;
    record->amount_cents = opened->amount_cents;
    memcpy(record->subject, opened->subject, CLUB_ID_BYTES);
    memcpy(record->title, opened->title, NOTIFY_TITLE_BYTES);
    record->night = opened->night;
    record->kind = opened->kind;
    record->state = NOTIFY_STATE_OPEN;
}

static void fold_opened(notify_slice_t *slice, const ev_t *event) {
    notify_opened_t opened;
    uint32_t notification;
    if (!ev_get(event, notify_row(NOTIFY_OPENED), &opened, sizeof opened) || opened_is_ignored(slice, &opened)) {
        slice->n_ignored++;
        return;
    }
    notification = slice->n_records + 1u;
    record_fill(&slice->records[notification - 1u], &opened);
    notify_index_insert(slice, opened.kind, opened.subject, (uint16_t)notification);
    slice->n_records = notification;
    slice->n_open++;
}

static void fold_done(notify_slice_t *slice, const ev_t *event) {
    notify_done_t done;
    notify_record_t *record;
    if (!ev_get(event, notify_row(NOTIFY_DONE), &done, sizeof done) || done.id == 0 ||
        done.id > slice->n_records || done.id > NOTIFY_CAP ||
        slice->records[done.id - 1u].state == NOTIFY_STATE_DONE) {
        slice->n_ignored++;
        return;
    }
    record = &slice->records[done.id - 1u];
    record->state = NOTIFY_STATE_DONE;
    record->done_by = done.person;
    record->done_utc = done.done_utc;
    record->note_len = done.note_len;
    slice->n_open--;
}

void notify_fold(void *slice, const ev_t *event) {
    notify_slice_t *records = slice;
    if (records == NULL || event == NULL) return;
    switch (event->h.type) {
    case NOTIFY_OPENED: fold_opened(records, event); break;
    case NOTIFY_DONE: fold_done(records, event); break;
    case NOTIFY_REJECTED: records->n_rejected++; break;
    default: break;
    }
}

static notify_note_ref_t *note_ref(notify_notes_t *notes, uint32_t notification) {
    if (notification == 0 || notification > NOTIFY_CAP) return NULL;
    return &notes->refs[notification - 1u];
}

static void fold_note_reserved(notify_notes_t *notes, const ev_t *event) {
    notify_done_t done;
    notify_note_ref_t *ref;
    if (!ev_get(event, notify_row(NOTIFY_DONE), &done, sizeof done)) {
        notes->n_ignored++;
        return;
    }
    if (done.note_len == 0) return;
    ref = note_ref(notes, done.id);
    if (ref == NULL || ref->assigned != 0 || notes->used > NOTIFY_NOTE_POOL ||
        done.note_len > NOTIFY_NOTE_POOL - notes->used) {
        notes->n_ignored++;
        return;
    }
    memset(ref, 0, sizeof *ref);
    ref->at = notes->used;
    ref->note_len = done.note_len;
    ref->assigned = 1;
    notes->used += done.note_len;
}

static notify_note_ref_t *part_ref(notify_notes_t *notes, const textparts_part_t *part) {
    uint32_t notification = 0;
    notify_note_ref_t *ref;
    if (!club_id_to_u32(part->owner, &notification)) return NULL;
    ref = note_ref(notes, notification);
    if (ref == NULL || ref->assigned == 0 || textparts_complete(&ref->state)) return NULL;
    if (ref->at > NOTIFY_NOTE_POOL || ref->note_len > NOTIFY_NOTE_POOL - ref->at) return NULL;
    return ref;
}

static void fold_note_part(notify_notes_t *notes, const ev_t *event) {
    textparts_part_t part;
    notify_note_ref_t *ref;
    if (!ev_get(event, notify_row(NOTIFY_NOTE_SET), &part, sizeof part)) {
        notes->n_ignored++;
        return;
    }
    ref = part_ref(notes, &part);
    if (ref == NULL) {
        notes->n_ignored++;
        return;
    }
    if (textparts_apply(&ref->state, notes->pool + ref->at, ref->note_len, &part) == TEXTPARTS_REFUSED) {
        notes->n_ignored++;
    }
}

void notify_notes_fold(void *slice, const ev_t *event) {
    notify_notes_t *notes = slice;
    if (notes == NULL || event == NULL) return;
    switch (event->h.type) {
    case NOTIFY_DONE: fold_note_reserved(notes, event); break;
    case NOTIFY_NOTE_SET: fold_note_part(notes, event); break;
    default: break;
    }
}
