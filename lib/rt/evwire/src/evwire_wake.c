#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

static const char WAKE_ENTRY[] = "clock.wake";

static bool listed_by_a_library(const ev_catalog *catalog, const ev_entry *entry) {
    if (catalog->libraries == NULL || catalog->library_count > EV_MAX_LIBRARIES) return false;
    for (uint16_t library = 0; library < catalog->library_count; library++) {
        if (evwire_listed_at(catalog->libraries[library], entry) != EVWIRE_NONE) return true;
    }
    return false;
}

static bool own_wake(const evwire_walk *walk, uint16_t kind) {
    const ev_catalog *own = walk->subsystem_decl == NULL ? NULL : walk->subsystem_decl->catalog;
    const ev_entry *entry;
    if (own == NULL || evwire_scope_of(kind) != walk->scope) return false;
    entry = evcat_entry(own, kind);
    if (entry == NULL || !evwire_same_name(entry->name, WAKE_ENTRY)) return false;
    return listed_by_a_library(own, entry);
}

bool evwire_emits_only_wake(const evwire_walk *walk, uint16_t handler) {
    const ev_handler *declared = &walk->module->handlers[handler];
    for (uint16_t emit = 0; emit < declared->emit_count; emit++) {
        evwire_row row;
        evwire_emit_row(walk->module, handler, emit, &row);
        if (!own_wake(walk, evwire_row_kind(walk, &row, 0))) return false;
    }
    return declared->emit_count > 0;
}
