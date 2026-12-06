#include <string.h>

#include "systems/club/notify/alerts/alerts.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { BASE_TYPE_NOTIFY = 0x0B };

static notify_slice_t list_state;
static notify_notes_t notes_state;

const ev_type_t *fx_notify_row(uint16_t type) {
    for (size_t index = 0; index < notify_n_types; index++) {
        if (notify_types[index].id == type) return &notify_types[index];
    }
    return NULL;
}

bool fx_notify_type(uint16_t type) {
    return type >> 8 == BASE_TYPE_NOTIFY;
}

void fx_notify_fold(const ev_t *event) {
    notify_fold(&list_state, event);
    notify_notes_fold(&notes_state, event);
}

void fx_notify_reset(void) {
    memset(&list_state, 0, sizeof list_state);
    memset(&notes_state, 0, sizeof notes_state);
}

const void *fx_notify_slice(uint8_t slice, size_t *bytes) {
    if (slice == NOTIFY_SLICE) {
        *bytes = sizeof list_state;
        return &list_state;
    }
    if (slice != NOTIFY_NOTES_SLICE) return NULL;
    *bytes = sizeof notes_state;
    return &notes_state;
}

void fx_notify_opened(uint16_t kind, unsigned subject, int64_t raised, const char *title) {
    notify_opened_t payload;
    memset(&payload, 0, sizeof payload);
    payload.raised_utc = raised;
    payload.amount_cents = 4128;
    club_id_from_u32(payload.subject, subject);
    memcpy(payload.title, title, strlen(title) < sizeof payload.title ? strlen(title) : sizeof payload.title);
    payload.night = FX_FIRST_DAY;
    payload.kind = kind;
    fx_fact(NOTIFY_OPENED, &payload, sizeof payload);
}

static void note_parts(unsigned notification, const char *note) {
    textparts_part_t part;
    core_str_t text = {note, strlen(note)};
    size_t count = textparts_count(text);
    for (size_t index = 0; index < count; index++) {
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        club_id_from_u32(part.owner, notification);
        part.field = NOTIFY_FIELD_NOTE;
        fx_fact(NOTIFY_NOTE_SET, &part, sizeof part);
    }
}

void fx_notify_done(unsigned notification, uint32_t person, int64_t when, const char *note) {
    notify_done_t payload;
    memset(&payload, 0, sizeof payload);
    payload.id = notification;
    payload.person = person;
    payload.done_utc = when;
    payload.note_len = (uint16_t)strlen(note);
    fx_fact(NOTIFY_DONE, &payload, sizeof payload);
    note_parts(notification, note);
}

void fx_notify_rejected(unsigned notification) {
    notify_rejected_t payload = {notification, NOTIFY_MARK_DONE, NOTIFY_REJECT_UNKNOWN, 0};
    fx_fact(NOTIFY_REJECTED, &payload, sizeof payload);
}
