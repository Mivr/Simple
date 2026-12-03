#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/src/evreach_internal.h"

static bool is_foreign(uint16_t kind) {
    return kind != EV_NO_KIND && evreach_scope_of(kind) == EV_SCOPE_FOREIGN;
}

static bool unlinked(const evreach_walk *walk, const evreach_row *row, uint16_t kind) {
    bool routed_out;
    if (!is_foreign(kind)) return false;
    routed_out = evreach_routed_from(walk->application, walk->place.system, kind);
    if (row->form == EVREACH_EMIT) return !routed_out;
    if (row->form == EVREACH_FOLD && routed_out) return false;
    return !evreach_routed_into(walk->application, walk->place.system, kind);
}

static bool link_row(evreach_walk *walk, const evreach_row *row) {
    uint16_t kind = evreach_row_first(walk, row, unlinked);
    if (kind == EV_NO_KIND) return false;
    return evreach_fail(walk, EVWIRE_CROSS_WITHOUT_LINK, kind, row->number);
}

bool evreach_find_cross_without_link(evreach_walk *walk) {
    return evreach_each_row(walk, link_row);
}

bool evreach_outlet_of(const ev_application *application, uint16_t system, uint16_t kind) {
    const ev_system *declared = evreach_system(application, system);
    uint16_t outlets = evreach_outlet_count(declared);
    for (uint16_t outlet = 0; outlet < outlets; outlet++) {
        if (declared->outlets[outlet].kind == kind) return true;
    }
    return false;
}

static bool is_sought(const evreach_walk *walk, const evreach_row *row, uint16_t kind) {
    (void)row;
    return kind == walk->sought;
}

static bool consuming_row(evreach_walk *walk, const evreach_row *row) {
    if (row->form == EVREACH_EMIT) return false;
    if (evreach_row_first(walk, row, is_sought) == EV_NO_KIND) return false;
    walk->found = true;
    return true;
}

bool evreach_consumed_in(const ev_application *application, uint16_t system, uint16_t kind) {
    evreach_walk probe;
    evreach_walk_start(&probe, application);
    probe.sought = kind;
    probe.row_rule = consuming_row;
    (void)evreach_system_instances(&probe, system, evreach_instance_rows);
    return probe.found;
}

static bool unconsumed(const ev_application *application, uint16_t system, uint16_t kind) {
    const ev_entry *entry = evwire_kind_entry(application, system, kind);
    if (kind == EV_NO_KIND) return false;
    if (entry != NULL && entry->use == EV_RECORDED_ONLY) return false;
    if (evreach_routed_from(application, system, kind) || evreach_outlet_of(application, system, kind)) return false;
    return !evreach_consumed_in(application, system, kind);
}

static bool emitted_unconsumed(evreach_walk *walk, const evreach_row *row) {
    uint16_t kind;
    if (row->form != EVREACH_EMIT) return false;
    kind = evreach_row_kind(walk, row, 0);
    if (!unconsumed(walk->application, walk->place.system, kind)) return false;
    return evreach_fail(walk, EVWIRE_NO_SUBSCRIBER, kind, row->number);
}

static bool input_unconsumed(evreach_walk *walk, const ev_kind_ref *ref, uint16_t index) {
    if (!unconsumed(walk->application, walk->place.system, ref->kind)) return false;
    return evreach_fail(walk, EVWIRE_NO_SUBSCRIBER, ref->kind, index);
}

static bool delivery_unconsumed(evreach_walk *walk, const ev_route *route, uint16_t index) {
    if (evreach_system(walk->application, route->into) == NULL) return false;
    if (!unconsumed(walk->application, route->into, route->into_kind)) return false;
    walk->place = (evwire_place){route->into, EVWIRE_NONE, EVWIRE_NONE};
    return evreach_fail(walk, EVWIRE_NO_SUBSCRIBER, route->into_kind, index);
}

bool evreach_find_no_subscriber(evreach_walk *walk) {
    if (evreach_each_row(walk, emitted_unconsumed)) return true;
    if (evreach_each_input(walk, input_unconsumed)) return true;
    return evreach_each_route(walk, delivery_unconsumed);
}
