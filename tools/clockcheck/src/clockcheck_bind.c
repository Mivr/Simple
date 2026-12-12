#include <stddef.h>
#include <string.h>

#include "tools/clockcheck/src/clockcheck_internal.h"

static bool add_ticks(clockcheck_work *work, uint16_t system) {
    const ev_system *declared = work->application->systems[system];
    for (uint16_t index = 0; index < declared->input_count; index++) {
        const ev_kind_ref *input = &declared->inputs[index];
        if (input->entry != &clock_tick_entry) continue;
        if (work->binding_count >= CLOCKCHECK_BINDINGS) return false;
        work->bindings[work->binding_count] =
            (clockcheck_binding){.system = system, .scope = input->kind / EV_SCOPE_KINDS, .tick_kind = input->kind};
        work->binding_count++;
    }
    return true;
}

static void add_wakes(clockcheck_work *work, uint16_t system) {
    const ev_system *declared = work->application->systems[system];
    for (uint16_t index = 0; index < declared->outlet_count; index++) {
        const ev_kind_ref *outlet = &declared->outlets[index];
        clockcheck_binding *binding;
        if (outlet->entry != &clock_wake_entry) continue;
        binding = clockcheck_binding_of(work, system, outlet->kind / EV_SCOPE_KINDS);
        if (binding != NULL) binding->wake_kind = outlet->kind;
    }
}

static bool sound(const ev_application *application) {
    if (application == NULL || application->systems == NULL) return false;
    for (uint16_t system = 0; system < application->system_count; system++) {
        const ev_system *declared = application->systems[system];
        if (declared == NULL || (declared->inputs == NULL && declared->input_count != 0)) return false;
        if (declared->outlets == NULL && declared->outlet_count != 0) return false;
    }
    return true;
}

bool clockcheck_begin(clockcheck_work *work, const ev_application *application, clockcheck_sink sink, bool controlled) {
    if (work == NULL || !sound(application)) return false;
    memset(work, 0, sizeof *work);
    work->application = application;
    work->sink = sink;
    work->controlled = controlled;
    work->surveying = true;
    for (uint16_t system = 0; system < application->system_count; system++) {
        if (!add_ticks(work, system)) return false;
        add_wakes(work, system);
    }
    return true;
}

clockcheck_binding *clockcheck_binding_of(clockcheck_work *work, uint16_t system, uint16_t scope) {
    for (uint16_t index = 0; index < work->binding_count; index++) {
        clockcheck_binding *binding = &work->bindings[index];
        if (binding->system == system && binding->scope == scope) return binding;
    }
    return NULL;
}

static clockcheck_class class_of(const clockcheck_work *work, uint16_t system, const ev_head *head) {
    if (head->kind == EV_KIND_STARTED) return CLOCKCHECK_STARTED;
    if (head->kind == EV_KIND_STEP_REFUSED) return head->cause != 0 ? CLOCKCHECK_REFUSAL : CLOCKCHECK_OTHER;
    for (uint16_t index = 0; index < work->binding_count; index++) {
        const clockcheck_binding *binding = &work->bindings[index];
        if (binding->system != system) continue;
        if (binding->tick_kind == head->kind) return CLOCKCHECK_TICK;
        if (binding->wake_kind == head->kind) return CLOCKCHECK_WAKE;
    }
    return CLOCKCHECK_OTHER;
}

static void copy_payload(const rawfile_record *record, clockcheck_event *event) {
    bool tick = event->class == CLOCKCHECK_TICK;
    size_t wanted = tick ? sizeof event->tick : sizeof event->wake;
    if (record->head.len < wanted || record->payload == NULL) {
        event->class = CLOCKCHECK_SHORT;
        return;
    }
    if (tick) memcpy(&event->tick, record->payload, sizeof event->tick);
    if (!tick) memcpy(&event->wake, record->payload, sizeof event->wake);
}

static bool readable(const clockcheck_work *work, const rawfile_record *record) {
    if (work == NULL || record == NULL || work->application == NULL) return false;
    return record->type == RAWFILE_EVENT && record->system != 0 && record->system <= work->application->system_count;
}

bool clockcheck_classify(const clockcheck_work *work, const rawfile_record *record, clockcheck_event *event) {
    if (event == NULL || !readable(work, record)) return false;
    memset(event, 0, sizeof *event);
    event->system = record->system;
    event->system--;
    event->class = class_of(work, event->system, &record->head);
    if (event->class == CLOCKCHECK_OTHER) return false;
    event->scope = record->head.kind / EV_SCOPE_KINDS;
    event->group = record->group;
    event->time_us = record->head.time_us;
    if (event->class == CLOCKCHECK_TICK || event->class == CLOCKCHECK_WAKE) copy_payload(record, event);
    return true;
}
