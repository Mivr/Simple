#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

uint16_t evstep_relocate(const evplan_instance *instance, uint16_t kind) {
    uint16_t slot = (uint16_t)(kind % EV_SCOPE_KINDS);
    if (kind / EV_SCOPE_KINDS != EV_SCOPE_SLOT) return kind;
    if (slot >= instance->view.slot_count || slot >= EV_MAX_SLOTS) return EV_NO_KIND;
    return instance->slots[slot];
}

uint16_t evstep_emit_row(const evstep_turn *turn, uint16_t kind) {
    const ev_handler *handler = turn->handler;
    uint16_t count = handler->emits == NULL || handler->emit_count > EV_MAX_EMITS ? 0 : handler->emit_count;
    if (kind == EV_NO_KIND) return EVPLAN_NONE;
    for (uint16_t row = 0; row < count; row++) {
        if (evstep_relocate(turn->instance, handler->emits[row].kind) == kind) return row;
    }
    return EVPLAN_NONE;
}

static unsigned char *refused(evstep_work *work, ev_refusal reason, uint16_t kind) {
    evstep_refuse(work, reason, kind);
    return NULL;
}

static unsigned char *place(evstep_work *work, uint16_t kind, uint32_t len, uint16_t row) {
    unsigned char *record = work->area->bytes + work->end;
    rawfile_event event = {.system = (uint16_t)(work->system + 1u), .origin = NULL};
    uint32_t size;
    event.head = (ev_head){.len = len, .kind = kind, .reserved = 0, .seq = 0, .cause = work->turn.seq,
                           .time_us = work->time_us};
    size = rawfile_put_event(record, work->area->cap - work->end, &event);
    if (size == 0) return refused(work, EV_REFUSED_OVER_BUDGET, kind);
    work->turn.open = true;
    work->turn.open_at = work->end;
    work->turn.open_kind = kind;
    work->turn.open_row = row;
    work->end += size;
    return record + EVSTEP_EVENT_PAYLOAD_AT;
}

static const ev_entry *entry_of(const evstep_work *work, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(work->plan, work->system, kind);
    return row == NULL ? NULL : row->entry;
}

static uint32_t group_count(const ev_handler *handler, const uint16_t *counts, uint16_t row) {
    uint16_t group = handler->emits[row].group;
    uint32_t total = 0;
    if (group == 0) return 0;
    for (uint16_t other = 0; other < handler->emit_count && other < EV_MAX_EMITS; other++) {
        if (handler->emits[other].group == group) total += counts[other];
    }
    return total;
}

bool evstep_group_holds(const ev_handler *handler, const uint16_t *counts, uint16_t row, uint32_t more) {
    if (handler->emits[row].group == 0) return true;
    return group_count(handler, counts, row) + more <= handler->emits[row].group_most;
}

static ev_refusal size_refusal(const evstep_work *work, const ev_entry *entry, uint32_t len) {
    if (len < entry->fixed_bytes || (uint64_t)len > (uint64_t)entry->fixed_bytes + entry->tail_max_bytes) {
        return EV_REFUSED_BAD_LENGTH;
    }
    if ((uint64_t)work->end + rawfile_event_bytes(RAWFILE_EVENT, len) > work->limit) return EV_REFUSED_OVER_BUDGET;
    return EV_REFUSED_NONE;
}

static unsigned char *out_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    evstep_work *work = out->host;
    uint16_t real;
    uint16_t row;
    const ev_entry *entry;
    ev_refusal size_fault;
    if (work->fault.reason != EV_REFUSED_NONE || !work->turn.active) return NULL;
    real = evstep_relocate(work->turn.instance, kind);
    if (work->turn.open) return refused(work, EV_REFUSED_OPEN_RESERVATION, real);
    row = evstep_emit_row(&work->turn, real);
    entry = entry_of(work, real);
    if (row == EVPLAN_NONE || entry == NULL) return refused(work, EV_REFUSED_UNDECLARED_EMIT, real);
    if (work->turn.counts[row] >= work->turn.handler->emits[row].most ||
        !evstep_group_holds(work->turn.handler, work->turn.counts, row, 1)) {
        return refused(work, EV_REFUSED_TOO_MANY_EMITS, real);
    }
    size_fault = size_refusal(work, entry, len);
    if (size_fault != EV_REFUSED_NONE) return refused(work, size_fault, real);
    return place(work, real, len, row);
}

static void out_commit(ev_out *out) {
    evstep_work *work = out->host;
    if (work->fault.reason != EV_REFUSED_NONE || !work->turn.active) return;
    if (!work->turn.open) {
        evstep_refuse(work, EV_REFUSED_COMMIT_WITHOUT_RESERVE, EV_NO_KIND);
        return;
    }
    work->turn.open = false;
    work->turn.counts[work->turn.open_row]++;
    work->turn.committed++;
}

static void *out_scratch(ev_out *out, uint32_t *bytes) {
    evstep_work *work = out->host;
    uint32_t size = work->turn.active ? work->turn.scratch_bytes : 0;
    if (bytes != NULL) *bytes = size;
    return size == 0 ? NULL : work->engine->scratch;
}

void evstep_out_open(evstep_work *work) {
    work->out = (ev_out){.reserve = out_reserve, .commit = out_commit, .scratch = out_scratch, .host = work};
}
