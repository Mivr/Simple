#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static void fold_record(evreplay *replay, uint16_t system, const rawfile_record *record) {
    ev_head head = record->head;
    replay->watching.known = false;
    evstep_fold(&replay->plan, system, &head, record->payload);
}

evreplay_rc evreplay_fold_stored(evreplay *replay, const rawfile_record *record) {
    if (evreplay_in_range(replay)) replay->report.imported++;
    fold_record(replay, (uint16_t)(record->system - 1u), record);
    return EVREPLAY_SAME;
}

evreplay_rc evreplay_fold_unrouted(evreplay *replay, const rawfile_record *record) {
    replay->report.unrouted++;
    fold_record(replay, (uint16_t)(record->system - 1u), record);
    return EVREPLAY_SAME;
}

static bool foldable(const evreplay *replay, uint16_t system, const rawfile_record *record) {
    const evplan_kind *row = evplan_kind_of(&replay->plan, system, record->head.kind);
    if (row == NULL || row->entry == NULL) return false;
    return evcat_layout(row->entry, record->payload, record->head.len) == EVCAT_VALID;
}

static evreplay_rc refold_record(evreplay *replay, uint16_t system, const rawfile_record *record) {
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return EVREPLAY_SAME;
    if ((uint32_t)record->system != (uint32_t)system + 1u) return EVREPLAY_SAME;
    if (!foldable(replay, system, record)) return evreplay_fail(replay, EVREPLAY_CORRUPT, record);
    fold_record(replay, system, record);
    return EVREPLAY_SAME;
}

evreplay_rc evreplay_refold(evreplay *replay, uint16_t system, uint64_t end) {
    rawfile_cursor cursor;
    rawfile_record record;
    evreplay_rc result = EVREPLAY_SAME;
    replay->watching.known = false;
    evplan_clear_states(&replay->plan, system);
    if (!rawfile_cursor_init(&cursor, evreplay_spare(replay), replay->config.window_bytes, EVREPLAY_FIRST_RECORD)) {
        return EVREPLAY_ARG;
    }
    while (result == EVREPLAY_SAME) {
        rawfile_rc read = rawfile_next(&replay->file, &cursor, &record);
        if (read == RAWFILE_END) return EVREPLAY_SAME;
        if (read != RAWFILE_OK) return evreplay_of_file(read);
        if (record.offset >= end) return EVREPLAY_SAME;
        result = refold_record(replay, system, &record);
    }
    return result;
}
