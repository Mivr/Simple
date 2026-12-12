#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static bool refused(const evstep_work *work) {
    return work->fault.reason != EV_REFUSED_NONE;
}

static bool parse_at(const evstep_work *work, uint32_t offset, rawfile_record *record) {
    const unsigned char *bytes = work->area->bytes + offset;
    if (!rawfile_parse(bytes, work->end - offset, offset, record)) return false;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return false;
    return record->system == (uint32_t)work->system + 1u && record->size >= EV_RECORD_EVENT_OVERHEAD;
}

static bool running_at(const evstep_work *work, rawfile_record *record) {
    const unsigned char *place = work->area->bytes + work->start;
    if (!evstep_running_holds(work)) return false;
    memset(record, 0, sizeof *record);
    memcpy(&record->head, place + RAWFILE_RECEIVED_HEAD_AT, sizeof record->head);
    record->payload = place + EVSTEP_RECEIVED_PAYLOAD_AT;
    record->size = work->running;
    return true;
}

static bool record_at(const evstep_work *work, uint32_t offset, rawfile_record *record) {
    if (offset != work->start || work->running == 0) return parse_at(work, offset, record);
    return running_at(work, record);
}

const evplan_ref *evstep_ref_at(const evplan *plan, uint32_t first, uint32_t index) {
    uint64_t position = (uint64_t)first + index;
    if (position > UINT32_MAX) return NULL;
    return evplan_ref_at(plan, (uint32_t)position);
}

static void handle_all(evstep_work *work, const ev_head *head, const unsigned char *payload) {
    const evplan_kind *row = evplan_kind_of(work->plan, work->system, head->kind);
    uint16_t count = row == NULL ? 0 : row->handler_count;
    for (uint16_t index = 0; index < count && !refused(work); index++) {
        const evplan_ref *ref = evstep_ref_at(work->plan, row->handlers, index);
        if (ref != NULL) evstep_handle(work, ref, head, payload);
    }
}

static uint32_t process_record(evstep_work *work, uint32_t offset) {
    rawfile_record record;
    ev_head head;
    if (!record_at(work, offset, &record)) {
        evstep_refuse(work, EV_REFUSED_SEAL_BROKEN, EV_NO_KIND);
        return work->end;
    }
    memcpy(&head, &record.head, sizeof head);
    handle_all(work, &head, record.payload);
    if (refused(work)) return work->end;
    evstep_fold_step(work, &head, record.payload);
    return refused(work) ? work->end : offset + record.size;
}

void evstep_process(evstep_work *work) {
    uint32_t offset = work->start;
    while (offset < work->end && !refused(work)) offset = process_record(work, offset);
    if (!refused(work) && work->guard.watching != NULL && !evstep_watch_step_holds(work)) {
        evstep_refuse_unnamed(work, EV_REFUSED_STATE_CHANGED);
    }
    if (!refused(work) && work->engine->check_states) evstep_verify_seals(work);
    if (!refused(work) && work->engine->check_states) evstep_check_rest(work);
}

void evstep_verify_seals(evstep_work *work) {
    uint32_t offset = work->start;
    while (offset < work->end) {
        rawfile_record record;
        if (!record_at(work, offset, &record)) {
            evstep_refuse(work, EV_REFUSED_SEAL_BROKEN, EV_NO_KIND);
            return;
        }
        offset += record.size;
    }
}
