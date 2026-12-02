#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evplan/src/evplan_internal.h"

static void point_view(evplan_instance *instance) {
    const ev_module *module = instance->module;
    instance->view = (ev_view){.reads = instance->reads, .slots = instance->slots, .tail = NULL, .blob = NULL,
                               .host = NULL, .tail_bytes = 0, .reserved = 0};
    instance->view.read_count = evplan_listed(module->reads, module->read_count, EV_MAX_READS);
    instance->view.slot_count = evplan_listed(module->slots, module->slot_count, EV_MAX_SLOTS);
    instance->view.system = (uint16_t)(instance->system + 1u);
    instance->view.base = (uint16_t)(instance->scope * EV_SCOPE_KINDS);
}

static void seat_instance(evplan_work *work, const evplan_seat *seat, uint32_t row, uint16_t *selectors) {
    evplan_instance *instance = &work->plan->tables.instances[row];
    const ev_module *module = seat->instance->module;
    instance->module = module;
    instance->state = seat->instance->state;
    instance->initial = seat->instance->initial;
    instance->system = seat->place.system;
    instance->subsystem = seat->place.subsystem;
    instance->scope = seat->scope;
    instance->number = (uint16_t)(row - work->plan->systems[seat->place.system].first_instance);
    instance->first_selector = *selectors;
    instance->reserved = 0;
    memset(instance->reads, 0, sizeof instance->reads);
    evplan_primaries(work->plan->application, seat, instance->slots);
    point_view(instance);
    *selectors = (uint16_t)(*selectors + evplan_listed(module->selectors, module->selector_count, EV_MAX_SELECTORS));
}

static void seat_system(evplan_work *work, uint16_t system, uint32_t *next) {
    evplan_system *layout = &work->plan->systems[system];
    uint16_t selectors = 0;
    evplan_seat seat;
    layout->first_instance = *next;
    for (uint16_t number = 0; evplan_seat_at(work->plan->application, system, number, &seat); number++) {
        if (*next >= work->plan->tables.instance_cap || seat.instance->module == NULL || number >= EVPLAN_SEATS) {
            work->broken = true;
            return;
        }
        layout->instance_count = (uint16_t)(number + 1u);
        seat_instance(work, &seat, *next, &selectors);
        *next += 1;
    }
    layout->selector_count = selectors;
}

static ev_view_read read_target(const evplan *plan, const evplan_instance *reader, const char *name) {
    evplan_query query = {.name = name, .subsystem = reader->subsystem, .any_subsystem = false};
    ev_view_read read = {.state = NULL, .bytes = 0, .reserved = 0};
    uint16_t matches = 0;
    uint16_t selector = evplan_selector_find(plan, reader->system, &query, &matches);
    if (matches == 0 && reader->subsystem != EVPLAN_NONE) {
        query.subsystem = EVPLAN_NONE;
        selector = evplan_selector_find(plan, reader->system, &query, &matches);
    }
    if (matches == 0) return read;
    read.state = evplan_part(plan, reader->system, selector, &read.bytes);
    return read;
}

static void resolve_reads(evplan_work *work, uint16_t system) {
    for (uint16_t number = 0; number < work->plan->systems[system].instance_count; number++) {
        evplan_instance *reader = evplan_instance_row(work->plan, system, number);
        const ev_module *module = reader == NULL ? NULL : reader->module;
        if (module == NULL) {
            work->broken = true;
            return;
        }
        for (uint32_t read = 0; read < reader->view.read_count; read++) {
            reader->reads[read] = read_target(work->plan, reader, module->reads[read].selector);
            if (reader->reads[read].state == NULL) work->broken = true;
        }
    }
}

void evplan_fill_instances(evplan_work *work) {
    uint32_t next = 0;
    for (uint16_t system = 0; system < work->plan->system_count; system++) {
        seat_system(work, system, &next);
        resolve_reads(work, system);
    }
}
