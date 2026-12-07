#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

enum { USE_HANDLER = 1, USE_EMIT = 2, USE_FOLD = 4 };

static evwire_finding malformed(evwire_walk *walk, uint16_t other, uint64_t bytes, uint64_t limit) {
    evwire_detail detail = {.kind = EVWIRE_NONE, .other = other, .bytes = bytes, .limit = limit};
    return evwire_fail_detail(walk, EVWIRE_INSTANCE, &detail);
}

static bool parts_overlap(const ev_selector *left, const ev_selector *right) {
    uint64_t left_end = (uint64_t)left->offset + left->bytes;
    uint64_t right_end = (uint64_t)right->offset + right->bytes;
    return left->offset < right_end && right->offset < left_end;
}

static evwire_finding selector_part(evwire_walk *walk, uint16_t selector) {
    const ev_module *module = walk->module;
    const ev_selector *part = &module->selectors[selector];
    uint64_t end = (uint64_t)part->offset + part->bytes;
    if (part->bytes == 0 || end > module->state_bytes) return malformed(walk, selector, end, module->state_bytes);
    for (uint16_t earlier = 0; earlier < selector; earlier++) {
        if (parts_overlap(&module->selectors[earlier], part)) return malformed(walk, selector, end, earlier);
    }
    return EVWIRE_OK;
}

static evwire_finding instance_shape(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_module *module = walk->module;
    if (walk->instance_decl->state_bytes != module->state_bytes) {
        return malformed(walk, EVWIRE_NONE, walk->instance_decl->state_bytes, module->state_bytes);
    }
    if (walk->subsystem_decl == NULL && (module->handler_count > 0 || module->slot_count > 0)) {
        return malformed(walk, EVWIRE_NONE, 0, 0);
    }
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        evwire_finding finding = selector_part(walk, selector);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_instance(evwire_walk *walk) {
    return evwire_each_instance(walk, instance_shape);
}

static evwire_finding unresolved(evwire_walk *walk, uint16_t kind, uint16_t other) {
    return evwire_fail(walk, EVWIRE_SLOT, kind, other);
}

static evwire_finding slot_row(evwire_walk *walk, const evwire_row *row) {
    const ev_module *module = walk->module;
    uint16_t slot = row->kind % EV_SCOPE_KINDS;
    if (!evwire_is_slot(row->kind)) return EVWIRE_OK;
    if (slot >= module->slot_count) return unresolved(walk, row->kind, row->number);
    if (module->slots[slot] == NULL && row->form != EVWIRE_ROW_EMIT) return unresolved(walk, row->kind, row->number);
    if (row->entry != module->slots[slot]) return unresolved(walk, row->kind, row->number);
    return EVWIRE_OK;
}

static uint32_t handler_use(const ev_module *module, uint16_t kind) {
    uint32_t use = 0;
    for (uint16_t handler = 0; handler < module->handler_count; handler++) {
        const ev_handler *row = &module->handlers[handler];
        if (row->kind == kind) use |= USE_HANDLER;
        for (uint16_t emit = 0; emit < row->emit_count; emit++) {
            if (row->emits[emit].kind == kind) use |= USE_EMIT;
        }
    }
    return use;
}

static uint32_t fold_use(const ev_module *module, uint16_t kind) {
    uint32_t use = 0;
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        const ev_selector *declared = &module->selectors[selector];
        for (uint16_t fold = 0; fold < declared->fold_count; fold++) {
            if (declared->folds[fold].kind == kind) use |= USE_FOLD;
        }
    }
    return use;
}

static bool fold_only(const ev_module *module, uint16_t slot) {
    uint16_t kind = (uint16_t)(EVWIRE_SLOT_BASE + slot);
    return handler_use(module, kind) == 0 && fold_use(module, kind) == USE_FOLD;
}

static bool handled_only_to_wake(const evwire_walk *walk, uint16_t slot) {
    const ev_module *module = walk->module;
    uint16_t kind = (uint16_t)(EVWIRE_SLOT_BASE + slot);
    if (handler_use(module, kind) != USE_HANDLER) return false;
    for (uint16_t handler = 0; handler < module->handler_count; handler++) {
        if (module->handlers[handler].kind == kind && !evwire_emits_only_wake(walk, handler)) return false;
    }
    return true;
}

static bool crossing_allowed(const evwire_walk *walk, uint16_t slot) {
    return fold_only(walk->module, slot) || handled_only_to_wake(walk, slot);
}

static bool bound_before(const ev_instance *instance, uint16_t index) {
    const ev_bind *bind = &instance->binds[index];
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        if (instance->binds[earlier].slot == bind->slot && instance->binds[earlier].kind == bind->kind) return true;
    }
    return false;
}

static bool other_subsystem(const evwire_walk *walk, uint16_t kind) {
    uint16_t scope = evwire_scope_of(kind);
    return scope >= EV_SCOPE_FIRST_SUBSYSTEM && scope <= EV_SCOPE_LAST_SUBSYSTEM && scope != walk->scope;
}

static evwire_finding bind_holds(evwire_walk *walk, uint16_t index) {
    const ev_bind *bind = &walk->instance_decl->binds[index];
    const ev_module *module = walk->module;
    const ev_entry *entry = evwire_system_entry(walk->system_decl, bind->kind);
    if (bind->slot >= module->slot_count || entry == NULL) return unresolved(walk, bind->kind, index);
    if (module->slots[bind->slot] != NULL && module->slots[bind->slot] != entry) {
        return unresolved(walk, bind->kind, index);
    }
    if (bound_before(walk->instance_decl, index)) return unresolved(walk, bind->kind, index);
    if (other_subsystem(walk, bind->kind) && !crossing_allowed(walk, bind->slot)) return unresolved(walk, bind->kind, index);
    return EVWIRE_OK;
}

static evwire_finding slots_resolve(evwire_walk *walk) {
    const ev_module *module = walk->module;
    for (uint16_t slot = 0; slot < module->slot_count; slot++) {
        if (module->slots[slot] == NULL) continue;
        if (evwire_resolve(walk->system_decl, walk->subsystem_decl, walk->instance_decl, slot) == EV_NO_KIND) {
            return unresolved(walk, (uint16_t)(EVWIRE_SLOT_BASE + slot), EVWIRE_NONE);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding instance_slots(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    evwire_finding finding;
    walk->row_rule = slot_row;
    finding = evwire_instance_rows(visit);
    for (uint16_t bind = 0; finding == EVWIRE_OK && bind < walk->instance_decl->bind_count; bind++) {
        finding = bind_holds(walk, bind);
    }
    if (finding != EVWIRE_OK) return finding;
    return slots_resolve(walk);
}

evwire_finding evwire_find_slot(evwire_walk *walk) {
    return evwire_each_instance(walk, instance_slots);
}
