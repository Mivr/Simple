#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static uint64_t stored_last(const rawfile_record *record, uint16_t listed, uint16_t system) {
    if (system >= listed) return 0;
    return evreplay_load64(record->body + EVREPLAY_IMPORT_HEAD_BYTES + (uint32_t)system * EVREPLAY_IMPORT_SEQ_BYTES);
}

static evreplay_rc ended_seqs(evreplay *replay, const rawfile_record *record) {
    uint16_t listed = evreplay_load16(record->body);
    uint16_t systems = evreplay_systems(replay);
    uint16_t count = listed > systems ? listed : systems;
    uint16_t system;
    if (listed > EV_MAX_SYSTEMS) return evreplay_fail(replay, EVREPLAY_CORRUPT, record);
    if (record->body_bytes < EVREPLAY_IMPORT_HEAD_BYTES + (uint32_t)listed * EVREPLAY_IMPORT_SEQ_BYTES) {
        return evreplay_fail(replay, EVREPLAY_CORRUPT, record);
    }
    for (system = 0; system < count; system++) {
        uint64_t walked = system < systems ? replay->next_seq[system] - 1u : 0;
        if (stored_last(record, listed, system) != walked) return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    }
    return EVREPLAY_SAME;
}

static bool ended_mark(const rawfile_record *record) {
    if (record->type != RAWFILE_IMPORT || record->body == NULL) return false;
    if (record->body_bytes < EVREPLAY_IMPORT_HEAD_BYTES) return false;
    return evreplay_load16(record->body + EVREPLAY_IMPORT_STATE_AT) == EVREPLAY_IMPORT_ENDED;
}

evreplay_rc evreplay_link(evreplay *replay, const rawfile_record *record) {
    evlink_rc result = evlink_apply(&replay->links, record);
    if (result != EVLINK_OK) {
        replay->report.links = result;
        return evreplay_fail(replay, evreplay_of_link(result), record);
    }
    if (ended_mark(record)) return ended_seqs(replay, record);
    return EVREPLAY_SAME;
}

bool evreplay_in_range(const evreplay *replay) {
    return evlink_last_step_group(&replay->links) == 0;
}

evreplay_rc evreplay_unfinished_import(evreplay *replay) {
    rawfile_cursor cursor;
    rawfile_record first;
    rawfile_rc result;
    if (evlink_import_end(&replay->links) != 0) return EVREPLAY_SAME;
    if (!rawfile_cursor_init(&cursor, evreplay_spare(replay), replay->config.window_bytes, EVREPLAY_FIRST_RECORD)) {
        return EVREPLAY_ARG;
    }
    result = rawfile_next(&replay->file, &cursor, &first);
    if (result == RAWFILE_END) return EVREPLAY_SAME;
    if (result != RAWFILE_OK) return evreplay_of_file(result);
    if (first.type != RAWFILE_IMPORT) return EVREPLAY_SAME;
    replay->report.links = EVLINK_IMPORT;
    replay->report.offset = first.offset;
    return EVREPLAY_IMPORT;
}

static evreplay_rc pending_into(evreplay *replay, uint16_t target) {
    evlink_delivery delivery;
    for (;;) {
        evlink_rc result = evlink_peek(&replay->links, target, &delivery);
        if (result == EVLINK_END || result == EVLINK_ARG) return EVREPLAY_SAME;
        if (result != EVLINK_OK) return evreplay_of_link(result);
        replay->report.pending++;
        evlink_take(&replay->links, target);
    }
}

evreplay_rc evreplay_pending_total(evreplay *replay) {
    evreplay_rc result = EVREPLAY_SAME;
    uint16_t target;
    for (target = 0; target < evreplay_systems(replay) && result == EVREPLAY_SAME; target++) {
        result = pending_into(replay, target);
    }
    return result;
}
