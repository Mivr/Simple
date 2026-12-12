#include <stddef.h>

#include "tools/clockcheck/src/clockcheck_internal.h"

static clockcheck_process placed_process(const clockcheck_work *work) {
    uint32_t index = work->report.processes - 1u;
    if (index >= CLOCKCHECK_PROCESSES) return (clockcheck_process){.sure = false};
    return work->processes[index];
}

void clockcheck_open_process(clockcheck_work *work, uint64_t group) {
    for (uint16_t index = 0; index < work->binding_count; index++) {
        clockcheck_binding *binding = &work->bindings[index];
        *binding = (clockcheck_binding){.system = binding->system, .scope = binding->scope,
                                        .tick_kind = binding->tick_kind, .wake_kind = binding->wake_kind};
    }
    work->report.processes++;
    work->in_process = true;
    work->start_group = group;
    work->unsure = false;
    work->stamped = false;
    work->last_us = 0;
    work->place = work->surveying ? (clockcheck_process){.sure = false} : placed_process(work);
}

static void store_survey(clockcheck_work *work) {
    uint32_t index = work->report.processes - 1u;
    work->place.sure = work->place.placed && work->stamped && !work->unsure;
    work->place.last_s = clockcheck_seconds(work->last_us);
    if (index < CLOCKCHECK_PROCESSES) work->processes[index] = work->place;
    work->in_process = false;
}

static bool answered_in_time(clockcheck_work *work, const clockcheck_binding *binding) {
    int64_t alive = work->place.last_s - work->place.offset;
    if (binding->bounded && alive > binding->bound + CLOCKCHECK_ASK_SLACK_S) {
        return clockcheck_fail(work, binding, CLOCKCHECK_L4, work->start_group);
    }
    if (binding->refused && alive > binding->refused_bound + CLOCKCHECK_ASK_SLACK_S) {
        return clockcheck_fail(work, binding, CLOCKCHECK_L6, work->start_group);
    }
    return true;
}

static bool open_in_time(clockcheck_work *work, clockcheck_binding *binding, bool at_end) {
    bool unsure = binding->unsure_open || binding->soft;
    if (!unsure && !binding->bounded && !binding->refused) return true;
    if (!at_end && unsure) return clockcheck_fail(work, binding, CLOCKCHECK_L3, work->start_group);
    binding->skipped = binding->skipped || unsure;
    if (unsure) return true;
    return answered_in_time(work, binding);
}

static bool close_binding(clockcheck_work *work, clockcheck_binding *binding, bool at_end) {
    if (binding->dense) return clockcheck_say_dense(work, binding);
    if (!open_in_time(work, binding, at_end)) return false;
    if (!binding->skipped) return true;
    return clockcheck_skip(work, binding);
}

bool clockcheck_close_process(clockcheck_work *work, bool at_end) {
    if (work->surveying) {
        store_survey(work);
        return true;
    }
    for (uint16_t index = 0; index < work->binding_count; index++) {
        if (!close_binding(work, &work->bindings[index], at_end)) return false;
    }
    work->in_process = false;
    return true;
}

clockcheck_rc clockcheck_end(clockcheck_work *work, clockcheck_report *report) {
    if (work == NULL || work->application == NULL || work->surveying) return CLOCKCHECK_ARG;
    if (work->report.result == CLOCKCHECK_OK && work->in_process) (void)clockcheck_close_process(work, true);
    if (work->report.result == CLOCKCHECK_OK) (void)clockcheck_say_totals(work);
    if (report != NULL) *report = work->report;
    return work->report.result;
}
