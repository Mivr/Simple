#include "lib/drv/root/tests/clockbind.h"

#include "lib/mod/clock/catalog/clock_catalog.h"

static bool clock_bound(const clockbind_table *table, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < table->count; index++) {
        const root_binding *binding = &table->bindings[index];
        if (binding->system == system && binding->kind == kind && binding->driver == ROOT_DRIVER_CLOCK) return true;
    }
    return false;
}

static bool wake_of(const ev_system *system, uint16_t tick_kind, uint16_t *wake_kind) {
    for (uint16_t index = 0; index < system->outlet_count; index++) {
        const ev_kind_ref *outlet = &system->outlets[index];
        if (outlet->entry != &clock_wake_entry) continue;
        if (outlet->kind / EV_SCOPE_KINDS != tick_kind / EV_SCOPE_KINDS) continue;
        *wake_kind = outlet->kind;
        return true;
    }
    return false;
}

static bool tick_gap(const clockbind_table *table, uint16_t system, uint16_t tick_kind, clockbind_gap *gap) {
    uint16_t wake_kind = 0;
    *gap = (clockbind_gap){.system = system, .kind = tick_kind};
    if (!wake_of(table->application->systems[system], tick_kind, &wake_kind)) return true;
    gap->kind = wake_kind;
    return !clock_bound(table, system, wake_kind);
}

static bool ticking(const ev_system *system) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].entry == &clock_tick_entry) return true;
    }
    return false;
}

static bool system_wake_gap(const clockbind_table *table, uint16_t system, clockbind_gap *gap) {
    const ev_system *declared = table->application->systems[system];
    for (uint16_t index = 0; index < declared->input_count; index++) {
        const ev_kind_ref *input = &declared->inputs[index];
        if (input->entry == &clock_tick_entry && tick_gap(table, system, input->kind, gap)) return true;
    }
    return false;
}

bool clockbind_wake_gap(const clockbind_table *table, clockbind_gap *gap) {
    for (uint16_t system = 0; system < table->application->system_count; system++) {
        if (system_wake_gap(table, system, gap)) return true;
    }
    return false;
}

bool clockbind_refusal_gap(const clockbind_table *table, clockbind_gap *gap) {
    for (uint16_t system = 0; system < table->application->system_count; system++) {
        if (!ticking(table->application->systems[system])) continue;
        if (clock_bound(table, system, EV_KIND_STEP_REFUSED)) continue;
        *gap = (clockbind_gap){.system = system, .kind = EV_KIND_STEP_REFUSED};
        return true;
    }
    return false;
}
