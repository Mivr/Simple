#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

uint16_t evplan_listed(const void *list, uint16_t count, uint16_t cap) {
    if (list == NULL || count > cap) return 0;
    return count;
}

const ev_system *evplan_system_decl(const ev_application *application, uint16_t system) {
    if (application == NULL) return NULL;
    if (system >= evplan_listed(application->systems, application->system_count, EV_MAX_SYSTEMS)) return NULL;
    return application->systems[system];
}

static const ev_subsystem *subsystem_decl(const ev_system *system, uint16_t subsystem) {
    if (subsystem >= evplan_listed(system->subsystems, system->subsystem_count, EV_MAX_SUBSYSTEMS)) return NULL;
    return &system->subsystems[subsystem];
}

const ev_catalog *evplan_scope_catalog(const ev_system *system, uint16_t scope) {
    if (system == NULL) return NULL;
    if (scope == EV_SCOPE_RUNTIME) return &ev_rt_catalog;
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    if (scope < EV_SCOPE_FIRST_SUBSYSTEM || scope > EV_SCOPE_LAST_SUBSYSTEM) return NULL;
    for (uint16_t index = 0; index < EV_MAX_SUBSYSTEMS; index++) {
        const ev_subsystem *subsystem = subsystem_decl(system, index);
        if (subsystem == NULL) return NULL;
        if (subsystem->catalog != NULL && subsystem->catalog->scope == scope) return subsystem->catalog;
    }
    return NULL;
}

static uint16_t instances_of(const ev_subsystem *subsystem) {
    return evplan_listed(subsystem->instances, subsystem->instance_count, EV_MAX_INSTANCES);
}

uint16_t evplan_seat_count(const ev_system *system) {
    uint16_t count;
    if (system == NULL) return 0;
    count = evplan_listed(system->shared, system->shared_count, EV_MAX_SHARED);
    for (uint16_t index = 0; index < EV_MAX_SUBSYSTEMS; index++) {
        const ev_subsystem *subsystem = subsystem_decl(system, index);
        if (subsystem == NULL) break;
        count = (uint16_t)(count + instances_of(subsystem));
    }
    return count;
}

static bool seat_in_subsystems(const ev_system *system, uint16_t *left, evplan_seat *seat) {
    for (uint16_t index = 0; index < EV_MAX_SUBSYSTEMS; index++) {
        const ev_subsystem *subsystem = subsystem_decl(system, index);
        if (subsystem == NULL) return false;
        if (*left < instances_of(subsystem)) {
            seat->instance = &subsystem->instances[*left];
            seat->place.subsystem = index;
            seat->place.instance = *left;
            seat->scope = subsystem->catalog == NULL ? 0 : subsystem->catalog->scope;
            return true;
        }
        *left = (uint16_t)(*left - instances_of(subsystem));
    }
    return false;
}

bool evplan_seat_at(const ev_application *application, uint16_t system, uint16_t number, evplan_seat *seat) {
    uint16_t left = number;
    seat->system = evplan_system_decl(application, system);
    seat->place = (evwire_place){system, EVWIRE_NONE, EVWIRE_NONE};
    seat->instance = NULL;
    seat->scope = EV_SCOPE_RUNTIME;
    if (seat->system == NULL) return false;
    if (seat_in_subsystems(seat->system, &left, seat)) return seat->instance != NULL;
    if (left >= evplan_listed(seat->system->shared, seat->system->shared_count, EV_MAX_SHARED)) return false;
    seat->instance = &seat->system->shared[left];
    seat->place.instance = left;
    return true;
}

bool evplan_same_name(const char *left, const char *right) {
    if (left == NULL || right == NULL) return false;
    for (size_t index = 0; index < EVPLAN_NAME_BYTES; index++) {
        if (left[index] != right[index]) return false;
        if (left[index] == '\0') return true;
    }
    return false;
}
