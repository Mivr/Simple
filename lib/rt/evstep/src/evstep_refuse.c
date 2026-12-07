#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

_Static_assert(EVSTEP_REFUSAL_PAYLOAD_BYTES == sizeof(ev_step_refused), "a refusal record holds one rt.step_refused");

void evstep_refuse(evstep_work *work, ev_refusal reason, uint16_t emit_kind) {
    if (work->fault.reason != EV_REFUSED_NONE) return;
    work->fault.reason = reason;
    work->fault.emit_kind = emit_kind;
    work->fault.instance = work->turn.active ? work->turn.number : EV_NO_INSTANCE;
    work->fault.kind = work->turn.active ? work->turn.kind : work->input_kind;
    work->fault.at_seq = work->turn.active ? work->turn.seq : work->input_seq;
}

static void set_fault(evstep_work *work, ev_refusal reason, uint16_t instance, uint16_t kind) {
    work->fault.reason = reason;
    work->fault.emit_kind = EV_NO_KIND;
    work->fault.instance = instance;
    work->fault.kind = kind;
}

void evstep_refuse_unnamed(evstep_work *work, ev_refusal reason) {
    if (work->fault.reason != EV_REFUSED_NONE) return;
    set_fault(work, reason, EV_NO_INSTANCE, work->input_kind);
    work->fault.at_seq = work->input_seq;
}

void evstep_refuse_named(evstep_work *work, ev_refusal reason, uint16_t instance, const ev_head *head) {
    if (work->fault.reason != EV_REFUSED_NONE) return;
    set_fault(work, reason, instance, head->kind);
    work->fault.at_seq = head->seq;
}

void evstep_zero_step(evstep_work *work) {
    uint32_t last = work->engine->check_states ? work->area->cap : work->end;
    memset(work->area->bytes + work->start, 0, (size_t)(last - work->start));
    work->end = work->start;
}

static ev_step_refused refusal_payload(const evstep_work *work, const evstep_input *input) {
    ev_step_refused refusal;
    memset(&refusal, 0, sizeof refusal);
    refusal.at_seq = work->fault.at_seq;
    refusal.origin_seq = input->origin == NULL ? 0 : input->origin->seq;
    refusal.reason = (uint16_t)work->fault.reason;
    refusal.module = work->fault.instance;
    refusal.kind = work->fault.kind;
    refusal.emit_kind = work->fault.emit_kind;
    refusal.origin_system = input->origin == NULL ? 0 : input->origin->system;
    return refusal;
}

static uint32_t put_refusal(evstep_work *work, uint32_t offset, const ev_step_refused *refusal) {
    unsigned char *place = work->area->bytes + offset;
    rawfile_event event = {.system = (uint16_t)(work->system + 1u), .origin = NULL};
    uint32_t size;
    event.head = (ev_head){.len = EVSTEP_REFUSAL_PAYLOAD_BYTES, .kind = EV_KIND_STEP_REFUSED, .reserved = 0,
                           .seq = work->input_seq + 1u, .cause = work->input_seq, .time_us = work->time_us};
    size = rawfile_put_event(place, work->area->cap - offset, &event);
    if (size == 0) return 0;
    memcpy(place + EVSTEP_EVENT_PAYLOAD_AT, refusal, sizeof *refusal);
    return rawfile_seal(place, size) ? size : 0;
}

void evstep_refusal_record(evstep_work *work, const evstep_input *input) {
    ev_step_refused refusal = refusal_payload(work, input);
    uint32_t input_bytes;
    evstep_zero_step(work);
    input_bytes = evstep_put_stored(work, input);
    work->end = work->start + input_bytes;
    work->end += put_refusal(work, work->end, &refusal);
    work->records = 2;
    work->next_seq = work->input_seq + 2u;
}
