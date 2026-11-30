#include <string.h>

#include "systems/club/notify/alerts/src/notify_internal.h"

static core_str_t no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

bool notify_raised(const notify_slice_t *slice, uint16_t kind, const uint8_t subject[16]) {
    if (slice == NULL || subject == NULL) return false;
    return notify_index_find(slice, kind, subject) != 0;
}

const notify_record_t *notify_get(const notify_slice_t *slice, uint32_t notification) {
    if (slice == NULL || notification == 0 || notification > slice->n_records || notification > NOTIFY_CAP) {
        return NULL;
    }
    return &slice->records[notification - 1u];
}

core_str_t notify_title(const notify_record_t *record) {
    const char *zero;
    core_str_t title;
    if (record == NULL) return no_text();
    zero = memchr(record->title, 0, NOTIFY_TITLE_BYTES);
    title.ptr = record->title;
    title.len = zero == NULL ? NOTIFY_TITLE_BYTES : (size_t)(zero - record->title);
    return title;
}

uint32_t notify_count(const notify_slice_t *slice) {
    return slice == NULL ? 0 : slice->n_records;
}

uint32_t notify_open_count(const notify_slice_t *slice) {
    return slice == NULL ? 0 : slice->n_open;
}

uint32_t notify_free(const notify_slice_t *slice) {
    if (slice == NULL || slice->n_records >= NOTIFY_CAP) return 0;
    return NOTIFY_CAP - slice->n_records;
}

static const notify_note_ref_t *complete_ref(const notify_notes_t *notes, uint32_t notification) {
    const notify_note_ref_t *ref;
    if (notes == NULL || notification == 0 || notification > NOTIFY_CAP) return NULL;
    ref = &notes->refs[notification - 1u];
    if (ref->assigned == 0 || !textparts_complete(&ref->state)) return NULL;
    if (ref->at > NOTIFY_NOTE_POOL || ref->state.len > NOTIFY_NOTE_POOL - ref->at) return NULL;
    return ref;
}

core_str_t notify_note(const notify_notes_t *notes, uint32_t notification) {
    const notify_note_ref_t *ref = complete_ref(notes, notification);
    if (ref == NULL) return no_text();
    return textparts_text(&ref->state, notes->pool + ref->at);
}

bool notify_note_complete(const notify_notes_t *notes, uint32_t notification) {
    return complete_ref(notes, notification) != NULL;
}

uint32_t notify_note_room(const notify_notes_t *notes) {
    if (notes == NULL || notes->used >= NOTIFY_NOTE_POOL) return 0;
    return NOTIFY_NOTE_POOL - notes->used;
}
