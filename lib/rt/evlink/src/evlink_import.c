#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

static evlink_rc begun_mark(evlink *links, const rawfile_record *record, uint16_t systems, evlink_reader *reader) {
    if (systems != 0 || !evlink_read_done(reader)) return EVLINK_CORRUPT;
    if (links->import_state != EVLINK_IMPORT_NONE || links->opened) return EVLINK_ORDER;
    if (record->offset != EVLINK_FIRST_RECORD || record->group != EVLINK_FIRST_RECORD) return EVLINK_ORDER;
    links->import_state = EVLINK_IMPORT_BEGUN;
    return EVLINK_OK;
}

static evlink_rc ended_mark(evlink *links, const rawfile_record *record, uint16_t systems, evlink_reader *reader) {
    if (systems > EV_MAX_SYSTEMS) return EVLINK_CORRUPT;
    evlink_read_bytes(reader, (uint32_t)systems * EVLINK_IMPORT_SEQ_BYTES);
    if (!evlink_read_done(reader)) return EVLINK_CORRUPT;
    if (links->import_state != EVLINK_IMPORT_BEGUN || links->opened) return EVLINK_ORDER;
    if (record->group != record->offset || record->offset > UINT64_MAX - record->size - RAWFILE_COMMIT_BYTES) {
        return EVLINK_ORDER;
    }
    links->import_state = EVLINK_IMPORT_ENDED;
    links->import_end = record->offset + record->size + RAWFILE_COMMIT_BYTES;
    return EVLINK_OK;
}

evlink_rc evlink_import_apply(evlink *links, const rawfile_record *record) {
    evlink_reader reader = evlink_reader_of(record->body, record->body_bytes);
    uint16_t systems = evlink_read16(&reader);
    uint16_t state = evlink_read16(&reader);
    evlink_read_zero(&reader, EVLINK_HEAD_ZERO_BYTES);
    if (reader.broken) return EVLINK_CORRUPT;
    if (state == EVLINK_IMPORT_BEGUN) return begun_mark(links, record, systems, &reader);
    if (state == EVLINK_IMPORT_ENDED) return ended_mark(links, record, systems, &reader);
    return EVLINK_CORRUPT;
}

bool evlink_inside_ended_group(const evlink *links, const rawfile_record *record) {
    return links->import_state == EVLINK_IMPORT_ENDED && record->offset < links->import_end;
}
