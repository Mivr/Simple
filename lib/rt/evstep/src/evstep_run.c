#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static bool origin_holds(const evstep_input *input) {
    if (input->origin == NULL) return true;
    return input->origin->system != 0 && input->origin->system != (uint32_t)input->system + 1u;
}

static bool arguments_hold(const evstep_engine *engine, const evstep_input *input, const evstep_area *area) {
    if (!evstep_engine_holds(engine, input->system) || !evstep_area_holds(area) || !origin_holds(input)) return false;
    if (input->head.seq == 0 || !evstep_seq_holds(input->head.seq)) return false;
    return evstep_outside(area, input->payload, input->head.len);
}

static bool is_input(const evplan_kind *row, const evstep_input *input) {
    if (input->origin == NULL) return (row->flags & EVPLAN_INPUT) != 0;
    return (row->flags & EVPLAN_ROUTED_IN) != 0 || input->head.kind == EV_KIND_STEP_REFUSED;
}

static uint64_t input_bytes(const evstep_input *input) {
    rawfile_type type = input->origin == NULL ? RAWFILE_EVENT : RAWFILE_RECEIVED;
    return rawfile_event_bytes(type, input->head.len);
}

uint32_t evstep_reservation(const evplan *plan, uint16_t system, uint16_t kind, bool routed) {
    uint32_t step_bytes = evplan_step_bytes(plan, system);
    uint64_t bound = evplan_step_bound(plan, system, kind, routed);
    if (plan->mode != EVWIRE_STRICT || bound == 0 || bound > step_bytes) return step_bytes;
    return step_bytes - bound < EV_STEP_REFUSAL_BYTES ? step_bytes : (uint32_t)bound + EV_STEP_REFUSAL_BYTES;
}

static evstep_rc run_checks(const evstep_engine *engine, const evstep_input *input, const evstep_area *area,
                            uint32_t *reservation) {
    const evplan_kind *row;
    if (!arguments_hold(engine, input, area)) return EVSTEP_ARG;
    *reservation = evstep_reservation(engine->plan, input->system, input->head.kind, input->origin != NULL);
    if ((uint64_t)area->cap - area->used < *reservation) return EVSTEP_NO_ROOM;
    row = evplan_kind_of(engine->plan, input->system, input->head.kind);
    if (row == NULL || !is_input(row, input)) return EVSTEP_NOT_INPUT;
    if (!evstep_valid(row->entry, input->payload, input->head.len, input->stored)) return EVSTEP_INVALID;
    if (input_bytes(input) + EV_STEP_REFUSAL_BYTES > *reservation) return EVSTEP_NO_ROOM;
    if (engine->check_states && !evstep_area_clear(area)) return EVSTEP_ARG;
    return EVSTEP_DONE;
}

void evstep_limit(evstep_work *work, uint32_t reservation) {
    work->limit = (uint64_t)work->start + reservation;
    work->limit = work->limit > EV_STEP_REFUSAL_BYTES ? work->limit - EV_STEP_REFUSAL_BYTES : 0;
}

void evstep_begin(evstep_work *work, const evstep_engine *engine, evstep_area *area, uint16_t system) {
    memset(work, 0, sizeof *work);
    work->engine = engine;
    work->plan = engine->plan;
    work->area = area;
    work->system = system;
    work->start = area->used;
    work->end = area->used;
    evstep_limit(work, evplan_step_bytes(engine->plan, system));
    work->fault.reason = EV_REFUSED_NONE;
    work->fault.instance = EV_NO_INSTANCE;
    work->fault.kind = EV_NO_KIND;
    work->fault.emit_kind = EV_NO_KIND;
    evstep_out_open(work);
}

void evstep_result_of(const evstep_work *work, evstep_result *result) {
    result->next_seq = work->next_seq;
    result->start = work->start;
    result->bytes = work->end - work->start;
    result->records = work->records;
    result->reason = work->fault.reason;
    result->instance = work->fault.instance;
    result->kind = work->fault.kind;
    result->emit_kind = work->fault.emit_kind;
    result->at_seq = work->fault.at_seq;
}

static bool start_input(evstep_work *work, const evstep_input *input) {
    uint32_t size;
    work->input_kind = input->head.kind;
    work->input_seq = input->head.seq;
    work->time_us = input->head.time_us;
    size = evstep_put_input(work, input);
    work->end = work->start + size;
    work->next_seq = input->head.seq + 1u;
    work->records = 1;
    return size != 0;
}

evstep_rc evstep_run(const evstep_engine *engine, const evstep_input *input, evstep_area *area,
                     evstep_result *result) {
    evstep_work work;
    evstep_rc checked;
    uint32_t reservation = 0;
    if (engine == NULL || input == NULL || area == NULL || result == NULL) return EVSTEP_ARG;
    checked = run_checks(engine, input, area, &reservation);
    if (checked != EVSTEP_DONE) return checked;
    evstep_begin(&work, engine, area, input->system);
    evstep_limit(&work, reservation);
    evstep_guard_open(&work, area->used, NULL, 0);
    if (!start_input(&work, input)) return EVSTEP_ARG;
    evstep_process(&work);
    if (work.fault.reason != EV_REFUSED_NONE) evstep_refusal_record(&work, input);
    area->used = work.end;
    evstep_result_of(&work, result);
    return work.fault.reason == EV_REFUSED_NONE ? EVSTEP_DONE : EVSTEP_REFUSED;
}
