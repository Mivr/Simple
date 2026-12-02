#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/src/evreach_internal.h"

static bool external_scope(uint16_t kind) {
    uint16_t scope = evreach_scope_of(kind);
    if (scope == EV_SCOPE_FOREIGN) return true;
    return scope >= EV_SCOPE_FIRST_SUBSYSTEM && scope <= EV_SCOPE_LAST_SUBSYSTEM;
}

static bool external_end(const ev_application *application, uint16_t system, uint16_t kind, const ev_entry *entry) {
    const ev_entry *listed = evwire_kind_entry(application, system, kind);
    if (listed == NULL || listed != entry || !external_scope(kind)) return false;
    return listed->border == EV_EXTERNAL;
}

static bool ends_out_of_range(evreach_walk *walk, const ev_route *route, uint16_t index) {
    uint16_t systems = evreach_system_count(walk->application);
    if (route->from >= systems) return evreach_route_fail(walk, route->from, route->from_kind, index);
    if (route->into >= systems) return evreach_route_fail(walk, route->into, route->into_kind, index);
    if (route->from == route->into) return evreach_route_fail(walk, route->from, route->from_kind, index);
    return false;
}

static bool ends_not_external(evreach_walk *walk, const ev_route *route, uint16_t index) {
    if (!external_end(walk->application, route->from, route->from_kind, route->entry)) {
        return evreach_route_fail(walk, route->from, route->from_kind, index);
    }
    if (!external_end(walk->application, route->into, route->into_kind, route->entry)) {
        return evreach_route_fail(walk, route->into, route->into_kind, index);
    }
    return false;
}

static bool same_source_and_target(const ev_route *left, const ev_route *right) {
    return left->from == right->from && left->from_kind == right->from_kind && left->into == right->into;
}

static bool delivered_twice(evreach_walk *walk, const ev_route *route, uint16_t index) {
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        if (!same_source_and_target(&walk->application->routes[earlier], route)) continue;
        return evreach_route_fail(walk, route->from, route->from_kind, index);
    }
    return false;
}

static bool malformed_route(evreach_walk *walk, const ev_route *route, uint16_t index) {
    if (ends_out_of_range(walk, route, index)) return true;
    if (ends_not_external(walk, route, index)) return true;
    return delivered_twice(walk, route, index);
}

bool evreach_find_route(evreach_walk *walk) {
    return evreach_each_route(walk, malformed_route);
}

bool evreach_routed_from(const ev_application *application, uint16_t system, uint16_t kind) {
    uint16_t routes = evreach_route_count(application);
    for (uint16_t route = 0; route < routes; route++) {
        if (application->routes[route].from == system && application->routes[route].from_kind == kind) return true;
    }
    return false;
}

bool evreach_routed_into(const ev_application *application, uint16_t system, uint16_t kind) {
    uint16_t routes = evreach_route_count(application);
    for (uint16_t route = 0; route < routes; route++) {
        if (application->routes[route].into == system && application->routes[route].into_kind == kind) return true;
    }
    return false;
}
