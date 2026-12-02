#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static const evplan_ref *ref_of(const evplan *plan, const evstep_call_args *call) {
    const evplan_kind *row = evplan_kind_of(plan, call->system, call->head.kind);
    uint16_t count = row == NULL ? 0 : row->handler_count;
    for (uint16_t index = 0; index < count; index++) {
        const evplan_ref *ref = evstep_ref_at(plan, row->handlers, index);
        if (ref != NULL && ref->instance == call->instance) return ref;
    }
    return NULL;
}

static evstep_rc call_checks(const evstep_engine *engine, const evstep_call_args *call, const evstep_area *area) {
    const evplan_kind *row;
    if (!evstep_engine_holds(engine, call->system) || !evstep_area_holds(area)) return EVSTEP_ARG;
    if (!evstep_seq_holds(call->head.seq) || !evstep_outside(area, call->payload, call->head.len)) return EVSTEP_ARG;
    if (ref_of(engine->plan, call) == NULL) return EVSTEP_ARG;
    if ((uint64_t)area->cap - area->used < evplan_step_bytes(engine->plan, call->system)) return EVSTEP_NO_ROOM;
    row = evplan_kind_of(engine->plan, call->system, call->head.kind);
    if (!evstep_valid(row->entry, call->payload, call->head.len, true)) return EVSTEP_INVALID;
    if (engine->check_states && !evstep_area_clear(area)) return EVSTEP_ARG;
    return EVSTEP_DONE;
}

static void finish_call(evstep_work *work) {
    if (work->fault.reason == EV_REFUSED_NONE && work->engine->check_states) evstep_check_rest(work);
    if (work->fault.reason == EV_REFUSED_NONE) return;
    evstep_zero_step(work);
    work->records = 0;
    work->next_seq = work->input_seq + 1u;
}

evstep_rc evstep_call(const evstep_engine *engine, const evstep_call_args *call, evstep_area *area,
                      evstep_result *result) {
    evstep_work work;
    evstep_rc checked;
    if (engine == NULL || call == NULL || area == NULL || result == NULL) return EVSTEP_ARG;
    checked = call_checks(engine, call, area);
    if (checked != EVSTEP_DONE) return checked;
    evstep_begin(&work, engine, area, call->system);
    evstep_guard_open(&work, 0, call->payload, call->head.len);
    work.input_kind = call->head.kind;
    work.input_seq = call->head.seq;
    work.time_us = call->head.time_us;
    work.next_seq = call->head.seq + 1u;
    evstep_handle(&work, ref_of(engine->plan, call), &call->head, call->payload);
    finish_call(&work);
    area->used = work.end;
    evstep_result_of(&work, result);
    return work.fault.reason == EV_REFUSED_NONE ? EVSTEP_DONE : EVSTEP_REFUSED;
}
