#include <stddef.h>

#include "apps/demo/app/tests/served_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

evplan_rc served_bench_build(served_bench *bench, evwire_mode mode) {
    evplan_args args = {.application = &demo_served_application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = DEMO_SERVED_PLAN_KINDS, .refs = bench->refs,
                                   .ref_cap = DEMO_SERVED_PLAN_REFS, .instances = bench->instances,
                                   .instance_cap = DEMO_SERVED_PLAN_INSTANCES}};
    return evplan_build(&bench->plan, &args, &bench->report);
}

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        if (system->subsystems[index].catalog->scope == scope) return system->subsystems[index].catalog;
    }
    return NULL;
}

const ev_entry *served_entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog;
    if (kind == EV_KIND_STEP_REFUSED) return &ev_rt_step_refused_entry;
    catalog = catalog_of(system, kind / EV_SCOPE_KINDS);
    if (catalog == NULL || kind % EV_SCOPE_KINDS >= catalog->entry_count) return NULL;
    return catalog->entries[kind % EV_SCOPE_KINDS];
}

static bool listed(const ev_kind_ref *refs, uint16_t count, uint16_t kind) {
    for (uint16_t index = 0; index < count; index++) {
        if (refs[index].kind == kind) return true;
    }
    return false;
}

bool served_outlet_of(const ev_system *system, uint16_t kind) {
    return listed(system->outlets, system->outlet_count, kind);
}

bool served_input_of(const ev_system *system, uint16_t kind) {
    return listed(system->inputs, system->input_count, kind);
}

static bool socket_entry(const ev_entry *entry) {
    return entry == &http_send_entry || entry == &http_received_entry || entry == &http_refused_entry ||
           entry == &ev_rt_step_refused_entry;
}

static bool driven(const ev_entry *entry) {
    return entry == &outcall_request_entry || entry == &io_blob_part_entry || entry == &io_blob_close_entry ||
           entry == &io_line_entry || socket_entry(entry);
}

static bool front_kind(const ev_system *system, uint16_t kind) {
    const ev_entry *entry = served_entry_of(system, kind);
    return entry == &http_received_entry || entry == &http_refused_entry || entry == &http_closed_entry;
}

static bool outcall_fits(const ev_system *system, const root_binding *binding) {
    uint16_t scope = binding->kind / EV_SCOPE_KINDS;
    if (served_entry_of(system, binding->kind) != &outcall_request_entry) return false;
    if (binding->reply / EV_SCOPE_KINDS != scope) return false;
    if (served_entry_of(system, binding->reply) != &outcall_answered_entry) return false;
    if (!served_input_of(system, binding->reply)) return false;
    for (uint16_t index = 0; index < catalog_of(system, scope)->entry_count; index++) {
        if (catalog_of(system, scope)->entries[index] == &io_blob_stored_entry) return true;
    }
    return false;
}

static bool clock_fits(const ev_system *system, const root_binding *binding, const ev_entry *entry) {
    if (entry == &ev_rt_step_refused_entry) return true;
    if (entry == &clock_wake_entry) return served_outlet_of(system, binding->kind);
    return entry == &clock_tick_entry && served_input_of(system, binding->kind);
}

static bool by_driver(const ev_system *system, const root_binding *binding) {
    const ev_entry *entry = served_entry_of(system, binding->kind);
    if (entry == NULL) return false;
    switch (binding->driver) {
        case ROOT_DRIVER_SOCKET: return socket_entry(entry);
        case ROOT_DRIVER_HTTPS: return outcall_fits(system, binding);
        case ROOT_DRIVER_CONSOLE: return entry == &io_line_entry;
        case ROOT_DRIVER_CLOCK: return clock_fits(system, binding, entry);
        case ROOT_DRIVER_DROP: return !driven(entry) && !front_kind(system, binding->kind);
        default: return false;
    }
}

bool served_binding_fits(const root_binding *binding) {
    const ev_system *system;
    if (binding->system >= demo_served_application.system_count) return false;
    system = demo_served_application.systems[binding->system];
    if (binding->driver != ROOT_DRIVER_CLOCK && binding->kind != EV_KIND_STEP_REFUSED &&
        !served_outlet_of(system, binding->kind)) {
        return false;
    }
    if (binding->driver == ROOT_DRIVER_SOCKET && binding->system != DEMO_SERVED_FRONT) return false;
    return by_driver(system, binding);
}

static uint16_t rows_in(const ev_system *system, uint16_t number, served_rows *found, uint16_t capacity) {
    uint16_t count = 0;
    for (uint16_t part = 0; part < system->subsystem_count; part++) {
        for (uint16_t slot = 0; slot < system->subsystems[part].instance_count; slot++) {
            const ev_instance *instance = &system->subsystems[part].instances[slot];
            if (instance->module != &declare_module || count >= capacity) continue;
            found[count++] = (served_rows){.system = number, .state = instance->initial};
        }
    }
    return count;
}

uint16_t served_rows_find(served_rows *found, uint16_t capacity) {
    uint16_t count = 0;
    for (uint16_t system = 0; system < demo_served_application.system_count; system++) {
        count = (uint16_t)(count + rows_in(demo_served_application.systems[system], system, found + count,
                                           (uint16_t)(capacity - count)));
    }
    return count;
}
