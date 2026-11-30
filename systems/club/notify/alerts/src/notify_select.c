#include "systems/club/notify/alerts/alerts.h"

static core_str_t notify_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

bool notify_raised(const notify_slice_t *slice, uint16_t kind, const uint8_t subject[16]) {
    (void)slice;
    (void)kind;
    (void)subject;
    return false;
}

const notify_record_t *notify_get(const notify_slice_t *slice, uint32_t notification) {
    (void)slice;
    (void)notification;
    return NULL;
}

core_str_t notify_title(const notify_record_t *record) {
    (void)record;
    return notify_no_text();
}

uint32_t notify_count(const notify_slice_t *slice) {
    (void)slice;
    return 0;
}

uint32_t notify_open_count(const notify_slice_t *slice) {
    (void)slice;
    return 0;
}

uint32_t notify_free(const notify_slice_t *slice) {
    (void)slice;
    return 0;
}

size_t notify_list(const notify_slice_t *slice, const notify_filter_t *filter, size_t skip, uint32_t *out,
                   size_t cap, size_t *matched) {
    (void)slice;
    (void)filter;
    (void)skip;
    (void)out;
    (void)cap;
    if (matched != NULL) *matched = 0;
    return 0;
}

core_str_t notify_note(const notify_notes_t *notes, uint32_t notification) {
    (void)notes;
    (void)notification;
    return notify_no_text();
}

bool notify_note_complete(const notify_notes_t *notes, uint32_t notification) {
    (void)notes;
    (void)notification;
    return false;
}

uint32_t notify_note_room(const notify_notes_t *notes) {
    (void)notes;
    return 0;
}
