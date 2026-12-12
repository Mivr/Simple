#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

static bool listed(const void *list, uint16_t count) {
    return list != NULL || count == 0;
}

static evwire_finding malformed(evwire_walk *walk, uint16_t kind, uint16_t other) {
    return evwire_fail(walk, EVWIRE_ARG, kind, other);
}

static evwire_finding application_arg(evwire_walk *walk) {
    const ev_application *application = walk->application;
    if (application->name == NULL || !listed(application->routes, application->route_count)) {
        return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    }
    if (!listed(application->systems, application->system_count)) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    for (uint16_t system = 0; system < application->system_count; system++) {
        if (application->systems[system] == NULL) {
            walk->system = system;
            return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding refs_arg(evwire_walk *walk, const ev_kind_ref *refs, uint16_t count) {
    if (!listed(refs, count)) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    for (uint16_t index = 0; index < count; index++) {
        if (refs[index].entry == NULL) return malformed(walk, refs[index].kind, index);
    }
    return EVWIRE_OK;
}

static evwire_finding system_arg(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_system *system = walk->system_decl;
    evwire_finding finding;
    if (system->name == NULL || !listed(system->subsystems, system->subsystem_count)) {
        return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    }
    if (!listed(system->shared, system->shared_count)) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    finding = refs_arg(walk, system->inputs, system->input_count);
    if (finding != EVWIRE_OK) return finding;
    return refs_arg(walk, system->outlets, system->outlet_count);
}

static evwire_finding subsystem_arg(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_subsystem *subsystem = walk->subsystem_decl;
    if (subsystem->name == NULL || subsystem->catalog == NULL) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    if (!listed(subsystem->instances, subsystem->instance_count)) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    return EVWIRE_OK;
}

static bool module_lists_hold(const ev_module *module) {
    if (module->name == NULL || !listed(module->handlers, module->handler_count)) return false;
    if (!listed(module->reads, module->read_count) || !listed(module->slots, module->slot_count)) return false;
    return listed(module->selectors, module->selector_count);
}

static evwire_finding selectors_arg(evwire_walk *walk) {
    const ev_module *module = walk->module;
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        const ev_selector *declared = &module->selectors[selector];
        if (declared->name == NULL || !listed(declared->folds, declared->fold_count)) {
            return malformed(walk, EVWIRE_NONE, selector);
        }
    }
    for (uint16_t read = 0; read < module->read_count; read++) {
        if (module->reads[read].selector == NULL) return malformed(walk, EVWIRE_NONE, read);
    }
    return EVWIRE_OK;
}

static evwire_finding instance_arg(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_instance *instance = walk->instance_decl;
    if (instance->module == NULL || !listed(instance->binds, instance->bind_count)) {
        return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    }
    if (instance->state == NULL && instance->state_bytes > 0) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    if (!module_lists_hold(instance->module)) return malformed(walk, EVWIRE_NONE, EVWIRE_NONE);
    return selectors_arg(walk);
}

static bool row_holds(const evwire_row *row) {
    if (row->form == EVWIRE_ROW_EMIT) return row->entry != NULL || evwire_is_slot(row->kind);
    if (row->entry == NULL) return false;
    if (row->form == EVWIRE_ROW_FOLD) return row->fold_row->fold != NULL;
    if (row->handler_row->handle == NULL) return false;
    return listed(row->handler_row->emits, row->handler_row->emit_count);
}

static bool group_elsewhere(const ev_module *module, uint16_t handler, uint16_t group) {
    for (uint16_t other = 0; other < module->handler_count; other++) {
        const ev_handler *declared = &module->handlers[other];
        if (other == handler || !listed(declared->emits, declared->emit_count)) continue;
        for (uint16_t emit = 0; emit < declared->emit_count; emit++) {
            if (declared->emits[emit].group == group) return true;
        }
    }
    return false;
}

static bool group_holds(const ev_module *module, const evwire_row *row) {
    const ev_emit *emit = row->emit_row;
    if (emit->group == 0) return emit->group_most == 0;
    for (uint16_t earlier = 0; earlier < row->index; earlier++) {
        const ev_emit *other = &row->handler_row->emits[earlier];
        if (other->group == emit->group && other->group_most != emit->group_most) return false;
    }
    return !group_elsewhere(module, row->handler, emit->group);
}

static evwire_finding row_arg(evwire_walk *walk, const evwire_row *row) {
    if (row_holds(row) && (row->form != EVWIRE_ROW_EMIT || group_holds(walk->module, row))) return EVWIRE_OK;
    return malformed(walk, row->kind, row->number);
}

static evwire_finding route_arg(evwire_walk *walk, const ev_route *route, uint16_t index) {
    (void)index;
    if (route->entry != NULL) return EVWIRE_OK;
    return evwire_route_fail(walk, EVWIRE_ARG, route->from, route->from_kind);
}

evwire_finding evwire_find_arg(evwire_walk *walk) {
    evwire_finding finding = application_arg(walk);
    if (finding == EVWIRE_OK) finding = evwire_each_system(walk, system_arg);
    if (finding == EVWIRE_OK) finding = evwire_each_subsystem(walk, subsystem_arg);
    if (finding == EVWIRE_OK) finding = evwire_each_instance(walk, instance_arg);
    if (finding == EVWIRE_OK) finding = evwire_each_row(walk, row_arg);
    if (finding == EVWIRE_OK) finding = evwire_each_route(walk, route_arg);
    return finding;
}
