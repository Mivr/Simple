#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

uint16_t evwire_row_first(const evwire_walk *walk, const evwire_row *row, evwire_kind_test test) {
    uint16_t count = evwire_row_kind_count(walk, row);
    for (uint16_t nth = 0; nth < count; nth++) {
        uint16_t kind = evwire_row_kind(walk, row, nth);
        if (test(walk, row, kind)) return kind;
    }
    return EVWIRE_NONE;
}

static const ev_system *system_of(const evwire_walk *walk, uint16_t system) {
    if (system >= walk->application->system_count) return NULL;
    return walk->application->systems[system];
}

static evwire_finding unknown_row(evwire_walk *walk, const evwire_row *row) {
    if (evwire_is_slot(row->kind) || evwire_system_entry(walk->system_decl, row->kind) != NULL) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_UNKNOWN_KIND, row->kind, row->number);
}

static evwire_finding unknown_ref(evwire_walk *walk, const ev_kind_ref *ref, uint16_t index) {
    if (evwire_system_entry(walk->system_decl, ref->kind) != NULL) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_UNKNOWN_KIND, ref->kind, index);
}

static evwire_finding unknown_route(evwire_walk *walk, const ev_route *route, uint16_t index) {
    const ev_system *origin = system_of(walk, route->from);
    const ev_system *target = system_of(walk, evwire_route_into(route));
    (void)index;
    if (origin != NULL && evwire_system_entry(origin, route->from_kind) == NULL) {
        return evwire_route_fail(walk, EVWIRE_UNKNOWN_KIND, route->from, route->from_kind);
    }
    if (target != NULL && evwire_system_entry(target, evwire_route_into_kind(route)) == NULL) {
        return evwire_route_fail(walk, EVWIRE_UNKNOWN_KIND, evwire_route_into(route), evwire_route_into_kind(route));
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_unknown_kind(evwire_walk *walk) {
    evwire_finding finding = evwire_each_row(walk, unknown_row);
    if (finding == EVWIRE_OK) finding = evwire_each_ref(walk, unknown_ref);
    if (finding == EVWIRE_OK) finding = evwire_each_route(walk, unknown_route);
    return finding;
}

static bool entry_differs(const evwire_walk *walk, const evwire_row *row, uint16_t kind) {
    return evwire_system_entry(walk->system_decl, kind) != row->entry;
}

static evwire_finding mismatch_row(evwire_walk *walk, const evwire_row *row) {
    evwire_detail detail = {.kind = row->kind, .other = row->number, .bytes = row->least, .limit = 0};
    uint16_t kind;
    if (row->entry == NULL) return EVWIRE_OK;
    kind = evwire_row_first(walk, row, entry_differs);
    if (kind != EVWIRE_NONE) return evwire_fail(walk, EVWIRE_ENTRY_MISMATCH, kind, row->number);
    if (row->form == EVWIRE_ROW_EMIT || row->least == row->entry->fixed_bytes) return EVWIRE_OK;
    detail.limit = row->entry->fixed_bytes;
    return evwire_fail_detail(walk, EVWIRE_ENTRY_MISMATCH, &detail);
}

static evwire_finding mismatch_ref(evwire_walk *walk, const ev_kind_ref *ref, uint16_t index) {
    if (evwire_system_entry(walk->system_decl, ref->kind) == ref->entry) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_ENTRY_MISMATCH, ref->kind, index);
}

static evwire_finding mismatch_route(evwire_walk *walk, const ev_route *route, uint16_t index) {
    const ev_system *origin = system_of(walk, route->from);
    const ev_system *target = system_of(walk, evwire_route_into(route));
    (void)index;
    if (origin != NULL && evwire_system_entry(origin, route->from_kind) != route->entry) {
        return evwire_route_fail(walk, EVWIRE_ENTRY_MISMATCH, route->from, route->from_kind);
    }
    if (target != NULL && evwire_system_entry(target, evwire_route_into_kind(route)) != route->entry) {
        return evwire_route_fail(walk, EVWIRE_ENTRY_MISMATCH, evwire_route_into(route), evwire_route_into_kind(route));
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_entry_mismatch(evwire_walk *walk) {
    evwire_finding finding = evwire_each_row(walk, mismatch_row);
    if (finding == EVWIRE_OK) finding = evwire_each_ref(walk, mismatch_ref);
    if (finding == EVWIRE_OK) finding = evwire_each_route(walk, mismatch_route);
    return finding;
}

static bool runtime_refused(const evwire_walk *walk, const evwire_row *row, uint16_t kind) {
    (void)walk;
    if (evwire_scope_of(kind) != EV_SCOPE_RUNTIME || row->form == EVWIRE_ROW_FOLD) return false;
    if (row->form == EVWIRE_ROW_EMIT) return true;
    return kind != EV_KIND_STARTED && kind != EV_KIND_STEP_REFUSED;
}

static evwire_finding runtime_row(evwire_walk *walk, const evwire_row *row) {
    uint16_t kind = evwire_row_first(walk, row, runtime_refused);
    if (kind == EVWIRE_NONE) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_RUNTIME_KIND, kind, row->number);
}

static evwire_finding runtime_ref(evwire_walk *walk, const ev_kind_ref *ref, uint16_t index) {
    if (evwire_scope_of(ref->kind) != EV_SCOPE_RUNTIME) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_RUNTIME_KIND, ref->kind, index);
}

static evwire_finding runtime_route(evwire_walk *walk, const ev_route *route, uint16_t index) {
    (void)index;
    if (evwire_scope_of(route->from_kind) == EV_SCOPE_RUNTIME) {
        return evwire_route_fail(walk, EVWIRE_RUNTIME_KIND, route->from, route->from_kind);
    }
    if (evwire_scope_of(evwire_route_into_kind(route)) == EV_SCOPE_RUNTIME) {
        return evwire_route_fail(walk, EVWIRE_RUNTIME_KIND, evwire_route_into(route), evwire_route_into_kind(route));
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_runtime_kind(evwire_walk *walk) {
    evwire_finding finding = evwire_each_row(walk, runtime_row);
    if (finding == EVWIRE_OK) finding = evwire_each_ref(walk, runtime_ref);
    if (finding == EVWIRE_OK) finding = evwire_each_route(walk, runtime_route);
    return finding;
}
