#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static evstep_engine engine_of(evreplay *replay) {
    evstep_engine engine = {&replay->plan,         replay->config.scratch,       replay->config.scratch_bytes,
                            true,                  replay->config.blobs,         replay->config.blob_context,
                            replay->pages,         EVREPLAY_PAGES,               &replay->watching};
    return engine;
}

static evstep_input input_of(const rawfile_record *record) {
    evstep_input input;
    input.system = (uint16_t)(record->system - 1u);
    input.stored = true;
    input.origin = record->type == RAWFILE_RECEIVED ? &record->origin : NULL;
    input.head = record->head;
    input.payload = record->payload;
    return input;
}

static evreplay_rc begin_step(evreplay *replay, const rawfile_record *record, evstep_rc ran,
                              const evstep_result *result) {
    replay->in_step = true;
    replay->refused = ran == EVSTEP_REFUSED;
    replay->step_system = (uint16_t)(record->system - 1u);
    replay->compared = result->start;
    replay->produced = result->start + result->bytes;
    replay->report.system = replay->step_system;
    replay->report.step_seq = record->head.seq;
    replay->report.offset = record->offset;
    return evreplay_compare(replay, record);
}

static evreplay_rc not_input(evreplay *replay, const rawfile_record *record) {
    if (record->type != RAWFILE_RECEIVED) return evreplay_fail(replay, EVREPLAY_ORPHAN, record);
    replay->report.steps++;
    replay->unrouted_step = true;
    replay->step_system = (uint16_t)(record->system - 1u);
    return evreplay_fold_unrouted(replay, record);
}

static evreplay_rc refused_to_run(evreplay *replay, const rawfile_record *record, evstep_rc ran) {
    if (ran == EVSTEP_NOT_INPUT) return not_input(replay, record);
    if (ran == EVSTEP_INVALID) return evreplay_fail(replay, EVREPLAY_SEQUENCE, record);
    if (ran == EVSTEP_NO_ROOM) {
        evreplay_fail(replay, EVREPLAY_DIFFERENT, record);
        return evreplay_differ(replay, record->offset, 0);
    }
    return evreplay_fail(replay, EVREPLAY_ARG, record);
}

evreplay_rc evreplay_start(evreplay *replay, const rawfile_record *record) {
    evstep_engine engine = engine_of(replay);
    evstep_input input = input_of(record);
    evstep_area area = {replay->area, 0, replay->area_cap};
    evstep_result result;
    evstep_rc ran;
    if (record->type == RAWFILE_EVENT && record->head.cause != 0) return evreplay_fail(replay, EVREPLAY_ORPHAN, record);
    if (record->offset < record->group || record->offset - record->group > replay->area_cap) {
        return evreplay_fail(replay, EVREPLAY_CORRUPT, record);
    }
    area.used = (uint32_t)(record->offset - record->group);
    ran = evstep_run(&engine, &input, &area, &result);
    if (ran != EVSTEP_DONE && ran != EVSTEP_REFUSED) return refused_to_run(replay, record, ran);
    return begin_step(replay, record, ran, &result);
}

static uint32_t first_difference(const unsigned char *stored, const unsigned char *made, uint32_t size,
                                 uint32_t made_bytes) {
    uint32_t index;
    for (index = EVREPLAY_CRC_BYTES; index < size; index++) {
        if (index >= made_bytes || stored[index] != made[index]) return index;
    }
    for (index = 0; index < EVREPLAY_CRC_BYTES && index < size; index++) {
        if (index >= made_bytes || stored[index] != made[index]) return index;
    }
    return size;
}

static evreplay_rc end_step(evreplay *replay, const rawfile_record *record) {
    bool refused = replay->refused;
    replay->in_step = false;
    replay->refused = false;
    replay->report.steps++;
    if (!refused) return EVREPLAY_SAME;
    return evreplay_refold(replay, replay->step_system, record->offset + record->size);
}

evreplay_rc evreplay_compare(evreplay *replay, const rawfile_record *record) {
    uint32_t made_bytes = replay->produced - replay->compared;
    uint32_t differs;
    if (record->offset != replay->report.offset || record->bytes == NULL) {
        return evreplay_differ(replay, record->offset, 0);
    }
    differs = first_difference(record->bytes, replay->area + replay->compared, record->size, made_bytes);
    if (differs < record->size) return evreplay_differ(replay, record->offset, differs);
    replay->compared += record->size;
    replay->report.offset += record->size;
    if (replay->compared < replay->produced) return EVREPLAY_SAME;
    return end_step(replay, record);
}
