#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/src/evreach_internal.h"

static uint16_t bounded(const void *list, uint16_t count, uint16_t cap) {
    if (list == NULL || count > cap) return 0;
    return count;
}

uint16_t evreach_system_count(const ev_application *application) {
    if (application == NULL) return 0;
    return bounded(application->systems, application->system_count, EV_MAX_SYSTEMS);
}

const ev_system *evreach_system(const ev_application *application, uint16_t system) {
    if (system >= evreach_system_count(application)) return NULL;
    return application->systems[system];
}

uint16_t evreach_subsystem_count(const ev_system *system) {
    if (system == NULL) return 0;
    return bounded(system->subsystems, system->subsystem_count, EV_MAX_SUBSYSTEMS);
}

uint16_t evreach_route_count(const ev_application *application) {
    if (application == NULL) return 0;
    return bounded(application->routes, application->route_count, EV_MAX_ROUTES);
}

uint16_t evreach_input_count(const ev_system *system) {
    if (system == NULL) return 0;
    return bounded(system->inputs, system->input_count, EV_MAX_INPUTS);
}

uint16_t evreach_outlet_count(const ev_system *system) {
    if (system == NULL) return 0;
    return bounded(system->outlets, system->outlet_count, EV_MAX_OUTLETS);
}

uint16_t evreach_handler_count(const ev_module *module) {
    if (module == NULL) return 0;
    return bounded(module->handlers, module->handler_count, EV_MAX_HANDLERS);
}

uint16_t evreach_emit_count(const ev_handler *handler) {
    if (handler == NULL) return 0;
    return bounded(handler->emits, handler->emit_count, EV_MAX_EMITS);
}

uint16_t evreach_selector_count(const ev_module *module) {
    if (module == NULL) return 0;
    return bounded(module->selectors, module->selector_count, EV_MAX_SELECTORS);
}

uint16_t evreach_fold_count(const ev_selector *selector) {
    if (selector == NULL) return 0;
    return bounded(selector->folds, selector->fold_count, EV_MAX_FOLDS);
}

uint16_t evreach_read_count(const ev_module *module) {
    if (module == NULL) return 0;
    return bounded(module->reads, module->read_count, EV_MAX_READS);
}

uint16_t evreach_bind_count(const ev_instance *instance) {
    if (instance == NULL) return 0;
    return bounded(instance->binds, instance->bind_count, EV_MAX_BINDS);
}

bool evreach_same_name(const char *left, const char *right) {
    if (left == NULL || right == NULL) return false;
    for (size_t index = 0; index <= EV_MAX_NAME_BYTES; index++) {
        if (left[index] != right[index]) return false;
        if (left[index] == '\0') return true;
    }
    return false;
}

uint16_t evreach_scope_of(uint16_t kind) {
    return (uint16_t)(kind / EV_SCOPE_KINDS);
}

static uint16_t further_bind(const ev_instance *instance, uint16_t slot, uint16_t nth) {
    uint16_t binds = evreach_bind_count(instance);
    uint16_t seen = 0;
    for (uint16_t bind = 0; bind < binds; bind++) {
        if (instance->binds[bind].slot != slot) continue;
        if (seen == nth) return instance->binds[bind].kind;
        seen++;
    }
    return EV_NO_KIND;
}

uint16_t evreach_row_kind(const evreach_walk *walk, const evreach_row *row, uint16_t nth) {
    uint16_t slot = (uint16_t)(row->kind % EV_SCOPE_KINDS);
    if (evreach_scope_of(row->kind) != EV_SCOPE_SLOT) return nth == 0 ? row->kind : EV_NO_KIND;
    if (nth == 0) return evwire_slot_kind(walk->application, &walk->place, slot);
    if (row->form == EVREACH_EMIT) return EV_NO_KIND;
    return further_bind(walk->instance_decl, slot, nth);
}

uint16_t evreach_row_first(const evreach_walk *walk, const evreach_row *row, evreach_kind_test test) {
    for (uint16_t nth = 0; nth <= EV_MAX_BINDS; nth++) {
        uint16_t kind = evreach_row_kind(walk, row, nth);
        if (kind == EV_NO_KIND) return EV_NO_KIND;
        if (test(walk, row, kind)) return kind;
    }
    return EV_NO_KIND;
}
