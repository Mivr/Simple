#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

static bool is_slot(uint16_t kind) {
    return kind / EV_SCOPE_KINDS == EV_SCOPE_SLOT;
}

static uint16_t bind_of_slot(const ev_instance *decl, uint16_t slot, uint16_t nth) {
    uint16_t binds = evplan_listed(decl->binds, decl->bind_count, EV_MAX_BINDS);
    uint16_t seen = 0;
    for (uint16_t index = 0; index < binds; index++) {
        if (decl->binds[index].slot != slot) continue;
        if (seen == nth) return decl->binds[index].kind;
        seen++;
    }
    return EV_NO_KIND;
}

void evplan_primaries(const ev_application *application, const evplan_seat *seat, uint16_t *primary) {
    uint16_t slots = 0;
    if (seat->instance != NULL && seat->instance->module != NULL) {
        slots = evplan_listed(seat->instance->module->slots, seat->instance->module->slot_count, EV_MAX_SLOTS);
    }
    for (uint16_t slot = 0; slot < EV_MAX_SLOTS; slot++) {
        primary[slot] = EV_NO_KIND;
        if (slot < slots) primary[slot] = evwire_slot_kind(application, &seat->place, slot);
    }
}

uint16_t evplan_row_kind(const ev_instance *decl, const uint16_t *primary, uint16_t kind, uint16_t nth) {
    uint16_t slot = (uint16_t)(kind % EV_SCOPE_KINDS);
    if (!is_slot(kind)) return nth == 0 ? kind : EV_NO_KIND;
    if (slot >= EV_MAX_SLOTS || primary[slot] == EV_NO_KIND) return EV_NO_KIND;
    if (nth == 0) return primary[slot];
    return bind_of_slot(decl, slot, nth);
}

uint16_t evplan_emit_kind(const uint16_t *primary, uint16_t kind) {
    uint16_t slot = (uint16_t)(kind % EV_SCOPE_KINDS);
    if (!is_slot(kind)) return kind;
    if (slot >= EV_MAX_SLOTS) return EV_NO_KIND;
    return primary[slot];
}

uint32_t evplan_row_kinds(const ev_instance *decl, const uint16_t *primary, uint16_t kind) {
    uint32_t count = 0;
    for (uint16_t nth = 0; nth <= EV_MAX_BINDS; nth++) {
        if (evplan_row_kind(decl, primary, kind, nth) == EV_NO_KIND) break;
        count++;
    }
    return count;
}
