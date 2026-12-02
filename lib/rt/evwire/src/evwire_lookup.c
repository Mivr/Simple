#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

bool evwire_is_slot(uint16_t kind) {
    return evwire_scope_of(kind) == EV_SCOPE_SLOT;
}

uint16_t evwire_scope_of(uint16_t kind) {
    return (uint16_t)(kind / EV_SCOPE_KINDS);
}

uint16_t evwire_kind_at(uint16_t scope, uint32_t index) {
    if (scope >= EV_SCOPE_COUNT || index >= EV_MAX_ENTRIES) return EV_NO_KIND;
    return (uint16_t)((uint32_t)scope * EV_SCOPE_KINDS + index);
}

void evwire_handler_row(const ev_module *module, uint16_t handler, evwire_row *row) {
    const ev_handler *declared = &module->handlers[handler];
    *row = (evwire_row){.form = EVWIRE_ROW_HANDLER, .kind = declared->kind, .number = handler, .handler = handler,
                        .selector = EVWIRE_NONE, .index = handler, .least = declared->least,
                        .entry = declared->entry, .handler_row = declared, .emit_row = NULL, .fold_row = NULL};
}

void evwire_emit_row(const ev_module *module, uint16_t handler, uint16_t emit, evwire_row *row) {
    const ev_handler *declared = &module->handlers[handler];
    const ev_emit *emitted = &declared->emits[emit];
    *row = (evwire_row){.form = EVWIRE_ROW_EMIT, .kind = emitted->kind, .number = handler, .handler = handler,
                        .selector = EVWIRE_NONE, .index = emit, .least = 0, .entry = emitted->entry,
                        .handler_row = declared, .emit_row = emitted, .fold_row = NULL};
}

void evwire_fold_row(const ev_module *module, uint16_t selector, uint16_t fold, evwire_row *row) {
    const ev_fold *declared = &module->selectors[selector].folds[fold];
    uint32_t number = (uint32_t)module->handler_count + fold;
    for (uint16_t earlier = 0; earlier < selector; earlier++) number += module->selectors[earlier].fold_count;
    *row = (evwire_row){.form = EVWIRE_ROW_FOLD, .kind = declared->kind, .number = EVWIRE_NONE,
                        .handler = EVWIRE_NONE, .selector = selector, .index = fold, .least = declared->least,
                        .entry = declared->entry, .handler_row = NULL, .emit_row = NULL, .fold_row = declared};
    if (number < EVWIRE_NONE) row->number = (uint16_t)number;
}

static bool binds_listed(const ev_instance *instance) {
    return instance->binds != NULL && instance->bind_count <= EV_MAX_BINDS;
}

uint16_t evwire_bind_of_slot(const ev_instance *instance, uint16_t slot, uint16_t nth) {
    uint16_t seen = 0;
    if (!binds_listed(instance)) return EV_NO_KIND;
    for (uint16_t index = 0; index < instance->bind_count; index++) {
        if (instance->binds[index].slot != slot) continue;
        if (seen == nth) return instance->binds[index].kind;
        seen++;
    }
    return EV_NO_KIND;
}

static uint16_t binds_of_slot(const ev_instance *instance, uint16_t slot) {
    uint16_t count = 0;
    if (!binds_listed(instance)) return 0;
    for (uint16_t index = 0; index < instance->bind_count; index++) {
        if (instance->binds[index].slot == slot) count++;
    }
    return count;
}

uint16_t evwire_listed_at(const ev_catalog *catalog, const ev_entry *entry) {
    if (catalog == NULL || catalog->entries == NULL || catalog->entry_count > EV_MAX_ENTRIES) return EVWIRE_NONE;
    for (uint16_t index = 0; index < catalog->entry_count; index++) {
        if (catalog->entries[index] == entry) return index;
    }
    return EVWIRE_NONE;
}

static bool own_scope(const ev_subsystem *subsystem) {
    if (subsystem == NULL || subsystem->catalog == NULL) return false;
    return subsystem->catalog->scope >= EV_SCOPE_FIRST_SUBSYSTEM && subsystem->catalog->scope <= EV_SCOPE_LAST_SUBSYSTEM;
}

static uint16_t default_kind(const ev_system *system, const ev_subsystem *subsystem, const ev_entry *entry) {
    uint16_t index = EVWIRE_NONE;
    if (own_scope(subsystem)) index = evwire_listed_at(subsystem->catalog, entry);
    if (index != EVWIRE_NONE) return evwire_kind_at(subsystem->catalog->scope, index);
    index = evwire_listed_at(system->foreign, entry);
    if (index == EVWIRE_NONE) return EV_NO_KIND;
    return evwire_kind_at(EV_SCOPE_FOREIGN, index);
}

uint16_t evwire_resolve(const ev_system *system, const ev_subsystem *subsystem, const ev_instance *instance,
                        uint16_t slot) {
    const ev_module *module;
    uint16_t bound;
    if (system == NULL || instance == NULL || instance->module == NULL) return EV_NO_KIND;
    module = instance->module;
    if (module->slots == NULL || module->slot_count > EV_MAX_SLOTS || slot >= module->slot_count) return EV_NO_KIND;
    bound = evwire_bind_of_slot(instance, slot, 0);
    if (bound != EV_NO_KIND || module->slots[slot] == NULL) return bound;
    return default_kind(system, subsystem, module->slots[slot]);
}

uint16_t evwire_row_kind(const evwire_walk *walk, const evwire_row *row, uint16_t nth) {
    uint16_t slot = row->kind % EV_SCOPE_KINDS;
    if (!evwire_is_slot(row->kind)) return nth == 0 ? row->kind : EV_NO_KIND;
    if (nth == 0) return evwire_resolve(walk->system_decl, walk->subsystem_decl, walk->instance_decl, slot);
    if (row->form == EVWIRE_ROW_EMIT) return EV_NO_KIND;
    return evwire_bind_of_slot(walk->instance_decl, slot, nth);
}

uint16_t evwire_row_kind_count(const evwire_walk *walk, const evwire_row *row) {
    uint16_t binds;
    if (!evwire_is_slot(row->kind)) return 1;
    if (evwire_row_kind(walk, row, 0) == EV_NO_KIND) return 0;
    binds = binds_of_slot(walk->instance_decl, row->kind % EV_SCOPE_KINDS);
    if (binds == 0 || row->form == EVWIRE_ROW_EMIT) return 1;
    return binds;
}

static const ev_entry *subsystem_entry(const ev_system *system, uint16_t kind) {
    uint16_t scope = evwire_scope_of(kind);
    if (system->subsystems == NULL || system->subsystem_count > EV_MAX_SUBSYSTEMS) return NULL;
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        const ev_catalog *catalog = system->subsystems[subsystem].catalog;
        if (catalog != NULL && catalog->scope == scope) return evcat_entry(catalog, kind);
    }
    return NULL;
}

const ev_entry *evwire_system_entry(const ev_system *system, uint16_t kind) {
    uint16_t scope = evwire_scope_of(kind);
    if (system == NULL) return NULL;
    if (scope == EV_SCOPE_RUNTIME) return evcat_entry(&ev_rt_catalog, kind);
    if (scope == EV_SCOPE_FOREIGN) return evcat_entry(system->foreign, kind);
    if (scope < EV_SCOPE_FIRST_SUBSYSTEM || scope > EV_SCOPE_LAST_SUBSYSTEM) return NULL;
    return subsystem_entry(system, kind);
}

static const ev_system *system_at(const ev_application *application, uint16_t system) {
    if (application == NULL || application->systems == NULL) return NULL;
    if (system >= application->system_count || system >= EV_MAX_SYSTEMS) return NULL;
    return application->systems[system];
}

const ev_entry *evwire_kind_entry(const ev_application *application, uint16_t system, uint16_t kind) {
    return evwire_system_entry(system_at(application, system), kind);
}

const ev_instance *evwire_numbered(const ev_system *system, uint16_t number) {
    uint32_t left = number;
    if (system->subsystems == NULL && system->subsystem_count > 0) return NULL;
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        const ev_subsystem *declared = &system->subsystems[subsystem];
        if (left < declared->instance_count) return &declared->instances[left];
        left -= declared->instance_count;
    }
    if (system->shared == NULL || left >= system->shared_count) return NULL;
    return &system->shared[left];
}

static const ev_instance *shared_at(const ev_system *system, uint16_t instance) {
    if (system->shared == NULL || system->shared_count > EV_MAX_SHARED || instance >= system->shared_count) return NULL;
    return &system->shared[instance];
}

static const ev_subsystem *subsystem_at(const ev_system *system, uint16_t subsystem) {
    if (system->subsystems == NULL || system->subsystem_count > EV_MAX_SUBSYSTEMS) return NULL;
    if (subsystem >= system->subsystem_count) return NULL;
    return &system->subsystems[subsystem];
}

const ev_instance *evwire_instance(const ev_application *application, const evwire_place *place) {
    const ev_system *system = place == NULL ? NULL : system_at(application, place->system);
    const ev_subsystem *subsystem;
    if (system == NULL) return NULL;
    if (place->subsystem == EVWIRE_NONE) return shared_at(system, place->instance);
    subsystem = subsystem_at(system, place->subsystem);
    if (subsystem == NULL || subsystem->instances == NULL || subsystem->instance_count > EV_MAX_INSTANCES) return NULL;
    if (place->instance >= subsystem->instance_count) return NULL;
    return &subsystem->instances[place->instance];
}

uint16_t evwire_slot_kind(const ev_application *application, const evwire_place *place, uint16_t slot) {
    const ev_instance *instance = evwire_instance(application, place);
    const ev_system *system;
    if (instance == NULL) return EV_NO_KIND;
    system = application->systems[place->system];
    if (place->subsystem == EVWIRE_NONE) return evwire_resolve(system, NULL, instance, slot);
    return evwire_resolve(system, &system->subsystems[place->subsystem], instance, slot);
}
