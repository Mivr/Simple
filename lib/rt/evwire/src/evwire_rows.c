#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

typedef void (*row_at)(const ev_module *module, uint16_t group, uint16_t index, evwire_row *row);

static void handler_at(const ev_module *module, uint16_t group, uint16_t index, evwire_row *row) {
    (void)group;
    evwire_handler_row(module, index, row);
}

static void emit_at(const ev_module *module, uint16_t group, uint16_t index, evwire_row *row) {
    evwire_emit_row(module, group, index, row);
}

static void fold_at(const ev_module *module, uint16_t group, uint16_t index, evwire_row *row) {
    evwire_fold_row(module, group, index, row);
}

static bool row_has_kind(const evwire_walk *walk, const evwire_row *row, uint16_t kind) {
    uint16_t count = evwire_row_kind_count(walk, row);
    for (uint16_t nth = 0; nth < count; nth++) {
        if (evwire_row_kind(walk, row, nth) == kind) return true;
    }
    return false;
}

static uint16_t kind_in_both(const evwire_walk *walk, const evwire_row *earlier, const evwire_row *later) {
    uint16_t count = evwire_row_kind_count(walk, later);
    for (uint16_t nth = 0; nth < count; nth++) {
        uint16_t kind = evwire_row_kind(walk, later, nth);
        if (row_has_kind(walk, earlier, kind)) return kind;
    }
    return EVWIRE_NONE;
}

static evwire_finding group_twice(evwire_walk *walk, row_at make, uint16_t group, uint16_t count) {
    for (uint16_t later = 1; later < count; later++) {
        evwire_row late_row;
        make(walk->module, group, later, &late_row);
        for (uint16_t earlier = 0; earlier < later; earlier++) {
            evwire_row early_row;
            uint16_t kind;
            make(walk->module, group, earlier, &early_row);
            kind = kind_in_both(walk, &early_row, &late_row);
            if (kind != EVWIRE_NONE) return evwire_fail(walk, EVWIRE_HANDLER_TWICE, kind, late_row.number);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding instance_twice(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_module *module = walk->module;
    evwire_finding finding = group_twice(walk, handler_at, 0, module->handler_count);
    for (uint16_t handler = 0; finding == EVWIRE_OK && handler < module->handler_count; handler++) {
        finding = group_twice(walk, emit_at, handler, module->handlers[handler].emit_count);
    }
    for (uint16_t selector = 0; finding == EVWIRE_OK && selector < module->selector_count; selector++) {
        finding = group_twice(walk, fold_at, selector, module->selectors[selector].fold_count);
    }
    return finding;
}

evwire_finding evwire_find_handler_twice(evwire_walk *walk) {
    return evwire_each_instance(walk, instance_twice);
}

static bool crosses(const evwire_walk *walk, const evwire_row *row, uint16_t kind) {
    const ev_entry *entry = evwire_system_entry(walk->system_decl, kind);
    (void)row;
    return entry != NULL && entry->border == EV_INTERNAL && evwire_scope_of(kind) != walk->scope;
}

static evwire_finding crossing_row(evwire_walk *walk, const evwire_row *row) {
    uint16_t kind = evwire_row_first(walk, row, crosses);
    if (kind == EVWIRE_NONE) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_INTERNAL_CROSSES, kind, row->number);
}

static evwire_finding crossing_route(evwire_walk *walk, const ev_route *route, uint16_t index) {
    (void)index;
    if (route->entry->border != EV_INTERNAL) return EVWIRE_OK;
    return evwire_route_fail(walk, EVWIRE_INTERNAL_CROSSES, route->from, route->from_kind);
}

evwire_finding evwire_find_internal_crosses(evwire_walk *walk) {
    evwire_finding finding = evwire_each_row(walk, crossing_row);
    if (finding == EVWIRE_OK) finding = evwire_each_route(walk, crossing_route);
    return finding;
}
