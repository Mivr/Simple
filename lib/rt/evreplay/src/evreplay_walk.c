#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static bool is_stream(const rawfile_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static void new_group(evreplay *replay) {
    if (replay->produced > 0 && replay->produced <= replay->area_cap) memset(replay->area, 0, replay->produced);
    replay->produced = 0;
    replay->compared = 0;
    replay->refused = false;
    replay->unrouted_step = false;
}

evreplay_rc evreplay_check_stored(evreplay *replay, const rawfile_record *record) {
    const evplan_kind *row;
    uint16_t system;
    if (record->system == 0 || record->system > evreplay_systems(replay)) {
        return evreplay_fail(replay, EVREPLAY_SYSTEMS, record);
    }
    system = (uint16_t)(record->system - 1u);
    row = evplan_kind_of(&replay->plan, system, record->head.kind);
    if (row == NULL || row->entry == NULL) return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    if (evcat_layout(row->entry, record->payload, record->head.len) != EVCAT_VALID) {
        return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    }
    if (record->head.seq != replay->next_seq[system] || record->head.seq == UINT64_MAX) {
        return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    }
    replay->next_seq[system]++;
    return EVREPLAY_SAME;
}

static evreplay_rc continue_step(evreplay *replay, const rawfile_record *record) {
    evreplay_rc result = evreplay_compare(replay, record);
    if (result != EVREPLAY_SAME) return result;
    return evreplay_link(replay, record);
}

static bool continues_unrouted(const evreplay *replay, const rawfile_record *record) {
    if (!replay->unrouted_step || record->type != RAWFILE_EVENT || record->head.cause == 0) return false;
    return (uint32_t)record->system == (uint32_t)replay->step_system + 1u;
}

static evreplay_rc fold_unrouted(evreplay *replay, const rawfile_record *record) {
    evreplay_rc result = evreplay_link(replay, record);
    if (result != EVREPLAY_SAME) return result;
    return evreplay_fold_unrouted(replay, record);
}

static bool outside_window(const evreplay *replay, const rawfile_record *record) {
    const evreplay_config *config = &replay->config;
    return record->group < config->verify_from || (config->verify_to != 0 && record->group >= config->verify_to);
}

static evreplay_rc take_record(evreplay *replay, const rawfile_record *record) {
    bool stream = is_stream(record);
    evreplay_rc result = stream ? evreplay_check_stored(replay, record) : EVREPLAY_SAME;
    if (result != EVREPLAY_SAME) return result;
    if (replay->in_step) return continue_step(replay, record);
    if (continues_unrouted(replay, record)) return fold_unrouted(replay, record);
    replay->unrouted_step = false;
    result = evreplay_link(replay, record);
    if (result != EVREPLAY_SAME || !stream) return result;
    if (replay->config.fold_only || evreplay_in_range(replay) || outside_window(replay, record)) {
        return evreplay_fold_stored(replay, record);
    }
    return evreplay_start(replay, record);
}

bool evreplay_visit(void *context, const rawfile_record *record) {
    evreplay *replay = context;
    evreplay_rc result;
    if (replay == NULL || record == NULL) return false;
    replay->report.records++;
    if (!replay->in_step && record->offset == record->group) new_group(replay);
    result = take_record(replay, record);
    if (result == EVREPLAY_SAME) return true;
    replay->report.result = result;
    return false;
}

static evreplay_rc unfinished_step(evreplay *replay) {
    replay->report.system = replay->step_system;
    return evreplay_differ(replay, replay->report.offset, 0);
}

evreplay_rc evreplay_after_walk(evreplay *replay) {
    evreplay_rc result;
    if (replay->in_step) return unfinished_step(replay);
    new_group(replay);
    if (!replay->config.fold_only) {
        result = evreplay_unfinished_import(replay);
        if (result != EVREPLAY_SAME) return result;
    }
    return evreplay_pending_total(replay);
}
