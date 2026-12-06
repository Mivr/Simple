#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootslots/rootslots.h"
#include "lib/drv/rootslots/src/rootslots_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

const ev_entry *root_entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog;
    uint16_t index = kind % EV_SCOPE_KINDS;
    if (kind == EV_KIND_STEP_REFUSED) return &ev_rt_step_refused_entry;
    if (kind == EV_KIND_STARTED) return &ev_rt_started_entry;
    catalog = kind / EV_SCOPE_KINDS == EV_SCOPE_RUNTIME ? NULL : catalog_of(system, kind / EV_SCOPE_KINDS);
    if (catalog == NULL || catalog->entries == NULL || index >= catalog->entry_count) return NULL;
    return catalog->entries[index];
}

static uint16_t kind_in_scope(const ev_system *system, uint16_t kind, const ev_entry *entry) {
    uint16_t scope = kind / EV_SCOPE_KINDS;
    const ev_catalog *catalog = scope == EV_SCOPE_RUNTIME ? NULL : catalog_of(system, scope);
    if (catalog == NULL || catalog->entries == NULL) return EVHOST_NONE;
    for (uint16_t index = 0; index < catalog->entry_count && index < EV_SCOPE_KINDS; index++) {
        if (catalog->entries[index] == entry) return (uint16_t)(scope * EV_SCOPE_KINDS + index);
    }
    return EVHOST_NONE;
}

bool root_slot_add(root_wiring *wiring, const root_wish *wish, uint8_t slot) {
    if (wiring->binding_count >= DRVLOOP_BINDINGS) return false;
    wiring->bindings[wiring->binding_count] = (drv_binding){.system = wish->system, .kind = wish->kind, .driver = slot};
    wiring->binding_count++;
    return true;
}

static blobs_kinds *store_known(root_wiring *wiring, const blobs_kinds *row) {
    for (uint16_t earlier = 0; earlier < wiring->store_count; earlier++) {
        blobs_kinds *known = &wiring->stores[earlier];
        if (known->system == row->system && known->stored_kind == row->stored_kind) return known;
    }
    return NULL;
}

static bool keep_store(root_wiring *wiring, const blobs_kinds *row) {
    blobs_kinds *known = store_known(wiring, row);
    if (known != NULL) {
        if (!row->stored_only) *known = *row;
        return true;
    }
    if (wiring->store_count >= BLOBS_KINDS) return false;
    wiring->stores[wiring->store_count] = *row;
    wiring->store_count++;
    return true;
}

static bool add_answer_store(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    blobs_kinds row = {.system = wish->system, .stored_only = true,
                       .stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry)};
    if (row.stored_kind == EVHOST_NONE) return false;
    return keep_store(wiring, &row);
}

static bool add_store(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    blobs_kinds row = {.system = wish->system, .part_kind = kind_in_scope(system, wish->kind, &io_blob_part_entry),
                       .close_kind = kind_in_scope(system, wish->kind, &io_blob_close_entry),
                       .stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry)};
    if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;
    return keep_store(wiring, &row);
}

static bool answered_by(const ev_system *system, const root_wish *wish, const ev_entry *answer) {
    if (wish->reply / EV_SCOPE_KINDS != wish->kind / EV_SCOPE_KINDS) return false;
    return root_entry_of(system, wish->reply) == answer;
}

bool root_socket_entry(const ev_entry *entry) {
    return entry == &http_send_entry || entry == &http_received_entry || entry == &http_refused_entry ||
           entry == &ev_rt_step_refused_entry;
}

bool root_wire_socket(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (wish->system != wiring->sockets.system) return false;
    if (!root_socket_entry(entry)) return false;
    return root_slot_add(wiring, wish, ROOT_SLOT_SOCKET);
}

bool root_wire_call(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    https_kinds row = {.system = wish->system, .answered_kind = wish->reply,
                       .stored_kind = kind_in_scope(system, wish->kind, &io_blob_stored_entry)};
    if (root_entry_of(system, wish->kind) != &outcall_request_entry) return false;
    if (!answered_by(system, wish, &outcall_answered_entry) || wiring->call_count >= HTTPS_SYSTEMS) return false;
    if (!add_answer_store(wiring, system, wish)) return false;
    wiring->calls[wiring->call_count] = row;
    wiring->call_count++;
    return root_slot_add(wiring, wish, ROOT_SLOT_HTTPS);
}

bool root_wire_store(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (entry != &io_blob_part_entry && entry != &io_blob_close_entry) return false;
    if (!answered_by(system, wish, &io_blob_stored_entry)) return false;
    if (!add_store(wiring, system, wish)) return false;
    return root_slot_add(wiring, wish, ROOT_SLOT_BLOBS);
}

bool root_wire_console(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    if (root_entry_of(system, wish->kind) != &io_line_entry) return false;
    return root_slot_add(wiring, wish, ROOT_SLOT_CONSOLE);
}

static uint16_t row_scope(const drvclock_binding *row) {
    uint16_t kind = row->tick_kind != 0 ? row->tick_kind : row->wake_kind;
    return (uint16_t)(kind / EV_SCOPE_KINDS);
}

static drvclock_binding *clock_row(root_wiring *wiring, const root_wish *wish) {
    uint16_t scope = (uint16_t)(wish->kind / EV_SCOPE_KINDS);
    drvclock_binding *row;
    for (uint16_t index = 0; index < wiring->tick_count; index++) {
        row = &wiring->clocks[index];
        if (row->system == wish->system && row_scope(row) == scope) return row;
    }
    if (wiring->tick_count >= DRVCLOCK_BINDINGS) return NULL;
    row = &wiring->clocks[wiring->tick_count];
    *row = (drvclock_binding){.system = wish->system};
    wiring->tick_count++;
    return row;
}

static bool wire_tick(root_wiring *wiring, const root_wish *wish) {
    drvclock_binding *row = clock_row(wiring, wish);
    if (row == NULL || row->tick_kind != 0) return false;
    row->tick_kind = wish->kind;
    return true;
}

static bool wire_wake(root_wiring *wiring, const root_wish *wish) {
    drvclock_binding *row = clock_row(wiring, wish);
    if (row == NULL || row->wake_kind != 0) return false;
    row->wake_kind = wish->kind;
    return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);
}

bool root_wire_clock(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (entry == &clock_wake_entry) return wire_wake(wiring, wish);
    if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);
    if (entry != &clock_tick_entry) return false;
    return wire_tick(wiring, wish);
}

static bool ticking(const root_wiring *wiring, uint16_t system) {
    for (uint16_t index = 0; index < wiring->tick_count; index++) {
        if (wiring->clocks[index].system == system && wiring->clocks[index].tick_kind != 0) return true;
    }
    return false;
}

static bool lone_wake(const root_wiring *wiring, uint16_t *system, uint16_t *kind) {
    for (uint16_t index = 0; index < wiring->tick_count; index++) {
        const drvclock_binding *row = &wiring->clocks[index];
        if (row->tick_kind != 0) continue;
        *system = row->system;
        *kind = row->wake_kind;
        return true;
    }
    return false;
}

static bool lone_refusal(const root_wiring *wiring, uint16_t *system, uint16_t *kind) {
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        const drv_binding *binding = &wiring->bindings[index];
        if (binding->driver != ROOT_SLOT_CLOCK || binding->kind != EV_KIND_STEP_REFUSED) continue;
        if (ticking(wiring, binding->system)) continue;
        *system = binding->system;
        *kind = binding->kind;
        return true;
    }
    return false;
}

bool root_clock_misfit(const root_wiring *wiring, uint16_t *system, uint16_t *kind) {
    if (lone_wake(wiring, system, kind)) return true;
    return lone_refusal(wiring, system, kind);
}
