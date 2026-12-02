#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/src/evplan_internal.h"

static bool listed(const void *list, uint16_t count, uint16_t cap) {
    return (list != NULL || count == 0) && count <= cap;
}

static bool module_holds(const ev_module *module) {
    if (module == NULL || !listed(module->handlers, module->handler_count, EV_MAX_HANDLERS)) return false;
    if (!listed(module->selectors, module->selector_count, EV_MAX_SELECTORS)) return false;
    if (!listed(module->slots, module->slot_count, EV_MAX_SLOTS)) return false;
    if (!listed(module->reads, module->read_count, EV_MAX_READS)) return false;
    for (uint16_t handler = 0; handler < module->handler_count; handler++) {
        if (!listed(module->handlers[handler].emits, module->handlers[handler].emit_count, EV_MAX_EMITS)) return false;
    }
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        if (!listed(module->selectors[selector].folds, module->selectors[selector].fold_count, EV_MAX_FOLDS)) return false;
    }
    return true;
}

static bool instances_hold(const ev_instance *instances, uint16_t count, uint16_t cap) {
    if (!listed(instances, count, cap)) return false;
    for (uint16_t index = 0; index < count; index++) {
        if (!listed(instances[index].binds, instances[index].bind_count, EV_MAX_BINDS)) return false;
        if (!module_holds(instances[index].module)) return false;
    }
    return true;
}

static bool catalog_holds(const ev_catalog *catalog) {
    return catalog == NULL || listed(catalog->entries, catalog->entry_count, EV_MAX_ENTRIES);
}

static bool system_lists_hold(const ev_system *system) {
    if (!listed(system->subsystems, system->subsystem_count, EV_MAX_SUBSYSTEMS)) return false;
    if (!listed(system->inputs, system->input_count, EV_MAX_INPUTS)) return false;
    if (!listed(system->outlets, system->outlet_count, EV_MAX_OUTLETS) || !catalog_holds(system->foreign)) return false;
    return instances_hold(system->shared, system->shared_count, EV_MAX_SHARED);
}

static bool system_holds(const ev_system *system) {
    if (system == NULL || !system_lists_hold(system)) return false;
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const ev_subsystem *subsystem = &system->subsystems[index];
        if (subsystem->catalog == NULL || !catalog_holds(subsystem->catalog)) return false;
        if (!instances_hold(subsystem->instances, subsystem->instance_count, EV_MAX_INSTANCES)) return false;
    }
    return true;
}

static bool application_holds(const ev_application *application) {
    if (application == NULL || !listed(application->systems, application->system_count, EV_MAX_SYSTEMS)) return false;
    if (!listed(application->routes, application->route_count, EV_MAX_ROUTES)) return false;
    for (uint16_t system = 0; system < application->system_count; system++) {
        if (!system_holds(application->systems[system])) return false;
    }
    return true;
}

static uint64_t kinds_of(const ev_system *system) {
    uint64_t kinds = ev_rt_catalog.entry_count;
    if (system->foreign != NULL) kinds += system->foreign->entry_count;
    for (uint16_t index = 0; index < system->subsystem_count; index++) kinds += system->subsystems[index].catalog->entry_count;
    return kinds;
}

static uint64_t refs_of(const ev_application *application, const evplan_seat *seat) {
    const ev_module *module = seat->instance->module;
    uint16_t primary[EV_MAX_SLOTS];
    uint64_t refs = 0;
    evplan_primaries(application, seat, primary);
    for (uint16_t handler = 0; handler < module->handler_count; handler++) {
        refs += evplan_row_kinds(seat->instance, primary, module->handlers[handler].kind);
    }
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        const ev_selector *declared = &module->selectors[selector];
        for (uint16_t fold = 0; fold < declared->fold_count; fold++) {
            refs += evplan_row_kinds(seat->instance, primary, declared->folds[fold].kind);
        }
    }
    return refs;
}

static uint64_t system_refs(const ev_application *application, uint16_t system, uint64_t *instances) {
    uint64_t refs = 0;
    evplan_seat seat;
    for (uint16_t number = 0; evplan_seat_at(application, system, number, &seat); number++) {
        refs += refs_of(application, &seat);
        *instances += 1;
    }
    return refs;
}

bool evplan_need(const ev_application *application, evplan_counts *counts) {
    uint64_t kinds = 0;
    uint64_t instances = 0;
    uint64_t refs;
    if (counts == NULL) return false;
    *counts = (evplan_counts){0, 0, 0};
    if (!application_holds(application)) return false;
    refs = application->route_count;
    for (uint16_t system = 0; system < application->system_count; system++) {
        kinds += kinds_of(application->systems[system]);
        refs += system_refs(application, system, &instances);
    }
    if (kinds > UINT32_MAX || refs > UINT32_MAX) return false;
    *counts = (evplan_counts){(uint32_t)kinds, (uint32_t)refs, (uint32_t)instances};
    return true;
}
