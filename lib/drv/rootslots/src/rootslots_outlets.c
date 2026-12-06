#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootslots/rootslots.h"
#include "lib/drv/rootslots/src/rootslots_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static uint16_t input_of(const ev_system *system, const ev_entry *entry) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].entry == entry) return system->inputs[index].kind;
    }
    return EVHOST_NONE;
}

bool root_wire_front(root_wiring *wiring, const ev_system *front, uint16_t index) {
    sock_kinds *kinds = &wiring->sockets;
    kinds->system = index;
    kinds->received_kind = input_of(front, &http_received_entry);
    kinds->refused_kind = input_of(front, &http_refused_entry);
    kinds->closed_kind = input_of(front, &http_closed_entry);
    return kinds->received_kind != EVHOST_NONE && kinds->refused_kind != EVHOST_NONE &&
           kinds->closed_kind != EVHOST_NONE;
}

static bool driven_entry(const ev_entry *entry) {
    return entry == &outcall_request_entry || entry == &io_blob_part_entry || entry == &io_blob_close_entry ||
           entry == &io_line_entry || entry == &clock_wake_entry || root_socket_entry(entry);
}

static bool front_kind(const root_wiring *wiring, const root_wish *wish) {
    const sock_kinds *kinds = &wiring->sockets;
    if (wish->system != kinds->system) return false;
    return wish->kind == kinds->received_kind || wish->kind == kinds->refused_kind || wish->kind == kinds->closed_kind;
}

bool root_wire_drop(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    const ev_entry *entry = root_entry_of(system, wish->kind);
    if (entry == NULL || driven_entry(entry) || front_kind(wiring, wish)) return false;
    return root_slot_add(wiring, wish, ROOT_SLOT_DROP);
}

static bool bound(const root_wiring *wiring, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        if (wiring->bindings[index].system == system && wiring->bindings[index].kind == kind) return true;
    }
    return false;
}

bool root_unbound_outlet(const root_wiring *wiring, const ev_application *application, uint16_t *system,
                         uint16_t *kind) {
    for (uint16_t index = 0; index < application->system_count; index++) {
        const ev_system *found = application->systems[index];
        for (uint16_t outlet = 0; outlet < found->outlet_count; outlet++) {
            uint16_t outlet_kind = found->outlets[outlet].kind;
            if (outlet_kind == EV_KIND_STEP_REFUSED || bound(wiring, index, outlet_kind)) continue;
            *system = index;
            *kind = outlet_kind;
            return true;
        }
    }
    return false;
}
