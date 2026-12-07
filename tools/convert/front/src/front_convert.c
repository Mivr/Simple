#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/front/src/front_convert_internal.h"

typedef struct front_convert_row {
    uint16_t old_type;
    uint16_t old_bytes;
} front_convert_row;

static const front_convert_row ROWS[] = {
    {OLD_NOTIFY_OPENED, sizeof(old_notify_opened_t)},
    {OLD_NOTIFY_DONE, sizeof(old_notify_done_t)},
    {OLD_NOTIFY_NOTE_SET, sizeof(old_notify_part_t)},
    {OLD_NOTIFY_REJECTED, sizeof(old_notify_rejected_t)},
};

_Static_assert(sizeof ROWS / sizeof ROWS[0] == 4, "four old stored kinds: opened, done, note_set and rejected");

static const front_convert_row *row_of(uint16_t type) {
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) {
        if (ROWS[index].old_type == type) return &ROWS[index];
    }
    return NULL;
}

bool front_convert_claims(uint16_t type) {
    return row_of(type) != NULL;
}

void front_convert_reset(front_convert *front, uint16_t system) {
    if (front == NULL) return;
    memset(front, 0, sizeof *front);
    front->system = system;
}

static convert_rc dispatch(front_convert *front, const convert_old *record, convert *frame) {
    switch (record->type) {
    case OLD_NOTIFY_OPENED: return front_convert_opened(front, record, frame);
    case OLD_NOTIFY_DONE: return front_convert_done(front, record, frame);
    case OLD_NOTIFY_NOTE_SET: return front_convert_part(front, record, frame);
    case OLD_NOTIFY_REJECTED: return front_convert_refused(front, record, frame);
    default: return CONVERT_UNMAPPED;
    }
}

static convert_rc map_record(void *context, const convert_old *record, convert *frame) {
    front_convert *front = context;
    const front_convert_row *row = row_of(record->type);
    if (row == NULL || record->version != OLD_NOTIFY_VERSION) return CONVERT_UNMAPPED;
    if (!front_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {
        return CONVERT_MAPPING;
    }
    if (front->held && record->type != OLD_NOTIFY_NOTE_SET) return front_convert_cut(front, frame);
    return dispatch(front, record, frame);
}

static convert_rc map_flush(void *context, convert *frame) {
    front_convert *front = context;
    return front->held ? front_convert_cut(front, frame) : CONVERT_OK;
}

convert_mapping front_convert_mapping(front_convert *front) {
    convert_mapping mapping = {front_convert_claims, map_record, map_flush, NULL, front};
    return mapping;
}
