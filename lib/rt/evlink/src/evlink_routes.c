#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

void evlink_routes_from_build(evlink *links) {
    uint16_t index;
    links->route_count = 0;
    for (index = 0; index < EV_MAX_ROUTES; index++) {
        const ev_route *route = evlink_route_decl(links, index);
        if (route == NULL) return;
        links->routes[index] = (evlink_route){route->from, route->from_kind, route->into, route->into_kind, UINT64_MAX,
                                              false};
        links->route_count++;
    }
}

void evlink_routes_forget(evlink *links) {
    uint16_t index;
    for (index = 0; index < links->route_count; index++) {
        links->routes[index].known = false;
        links->routes[index].since = UINT64_MAX;
    }
}

static bool same_route(const evlink_route *left, const evlink_route *right) {
    return left->from == right->from && left->from_kind == right->from_kind && left->into == right->into &&
           left->into_kind == right->into_kind;
}

bool evlink_build_has(const evlink *links, const evlink_route *stored) {
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        if (same_route(&links->routes[index], stored)) return true;
    }
    return false;
}

void evlink_route_match(evlink *links, const evlink_route *stored) {
    uint16_t index;
    for (index = 0; index < links->route_count; index++) {
        evlink_route *route = &links->routes[index];
        if (route->known || !same_route(route, stored)) continue;
        route->since = stored->since;
        route->known = true;
        return;
    }
}

static bool is_backfill(const evlink *links, uint16_t index) {
    const ev_route *route = evlink_route_decl(links, index);
    return route != NULL && route->backfill;
}

static bool known_target(const evlink *links, uint16_t target) {
    return target < EV_MAX_SYSTEMS && links->targets[target].known;
}

evlink_rc evlink_routes_place(evlink *links, uint64_t end) {
    uint16_t index;
    for (index = 0; index < links->route_count; index++) {
        const evlink_route *route = &links->routes[index];
        if (!route->known && is_backfill(links, index) && known_target(links, route->into)) return EVLINK_BACKFILL;
    }
    for (index = 0; index < links->route_count; index++) {
        evlink_route *route = &links->routes[index];
        if (route->known) continue;
        route->since = is_backfill(links, index) ? evlink_floor(links) : end;
    }
    return EVLINK_OK;
}

static uint64_t backfill_start(const evlink *links, uint16_t target, uint64_t end) {
    uint64_t start = end;
    uint16_t index;
    for (index = 0; index < links->route_count; index++) {
        const evlink_route *route = &links->routes[index];
        if (route->into == target && is_backfill(links, index) && route->since < start) start = route->since;
    }
    return start;
}

void evlink_targets_place(evlink *links, uint64_t end) {
    uint16_t target;
    for (target = 0; target < evlink_system_total(links); target++) {
        evlink_target *slot = &links->targets[target];
        if (slot->known) continue;
        slot->next = backfill_start(links, target, end);
        slot->known = true;
        slot->ready = false;
    }
}

static bool refusal_for(const rawfile_record *record, uint16_t target) {
    if (record->head.kind != EV_KIND_STEP_REFUSED || record->payload == NULL) return false;
    if (record->head.len < EVLINK_REFUSAL_ORIGIN_AT + 2u) return false;
    return (uint32_t)evlink_load16(record->payload + EVLINK_REFUSAL_ORIGIN_AT) == (uint32_t)target + 1u;
}

static bool route_for(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind) {
    uint16_t from = (uint16_t)(record->system - 1u);
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        const evlink_route *route = &links->routes[index];
        if (route->from != from || route->from_kind != record->head.kind || route->into != target) continue;
        if (route->since > record->offset) continue;
        *kind = route->into_kind;
        return true;
    }
    return false;
}

bool evlink_routed(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind) {
    if (links == NULL || record == NULL || kind == NULL || target >= evlink_system_total(links)) return false;
    if (record->type != RAWFILE_EVENT || record->system == 0 || (uint32_t)record->system == (uint32_t)target + 1u) return false;
    if (refusal_for(record, target)) {
        *kind = EV_KIND_STEP_REFUSED;
        return true;
    }
    return route_for(links, record, target, kind);
}
