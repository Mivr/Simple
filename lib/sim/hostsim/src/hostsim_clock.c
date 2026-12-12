#include <string.h>

#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/src/hostsim_internal.h"

enum { HOSTSIM_US = 1000000, HOSTSIM_US_PER_MS = 1000 };

uint32_t hostsim_second(const hostsim *sim) {
    const drvclock *clock_driver = &sim->memory.clock;
    uint64_t now = hostsim_now_of(sim);
    uint64_t seconds;
    if (!clock_driver->started || now <= clock_driver->origin_ms) return 0;
    seconds = (now - clock_driver->origin_ms) / DRVCLOCK_SECOND_MS;
    return seconds >= UINT32_MAX ? UINT32_MAX - 1u : seconds & UINT32_MAX;
}

static int64_t wall_us(const hostsim *sim) {
    ports_wall_t wall = sim->world.wall;
    ports_wall_time_t now = {0, 0};
    if (wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) return INT64_MIN;
    if (now.sec > INT64_MAX / HOSTSIM_US - 1 || now.sec < INT64_MIN / HOSTSIM_US + 1) return INT64_MIN;
    return now.sec * HOSTSIM_US + (int64_t)now.ms * HOSTSIM_US_PER_MS;
}

typedef struct probe_list {
    const hostsim_probe *rows;
    uint16_t count;
} probe_list;

static const clockwake_probe *probe_of(const ev_module *module, probe_list list) {
    for (uint16_t index = 0; index < list.count; index++) {
        if (list.rows[index].module == module) return list.rows[index].probe;
    }
    return NULL;
}

static uint16_t binding_of(const drvclock *clock_driver, const evplan_instance *instance) {
    for (uint16_t index = 0; index < clock_driver->config.binding_count; index++) {
        const drvclock_binding *binding = &clock_driver->bindings[index];
        if (binding->system == instance->system && binding->tick_kind / EV_SCOPE_KINDS == instance->scope) return index;
    }
    return DRVCLOCK_NO_BINDING;
}

static uint32_t wake_of(const evplan_instance *instance, const clockwake_probe *probe) {
    uint32_t wake_s = 0;
    memcpy(&wake_s, (const unsigned char *)instance->state + probe->wake_offset, sizeof wake_s);
    return wake_s;
}

static bool covered(const hostsim *sim, uint16_t binding, uint32_t need_s) {
    const drvclock *clock_driver = &sim->memory.clock;
    uint32_t now_s = hostsim_second(sim);
    uint32_t due = drvclock_due(clock_driver, binding);
    uint64_t latest = (uint64_t)now_s + need_s;
    if (binding == DRVCLOCK_NO_BINDING) return false;
    if (drvclock_holding(clock_driver, binding) || drvclock_last(clock_driver, binding) == now_s) return true;
    return due != 0 && due <= latest;
}

static bool instance_gap(const hostsim *sim, const evplan_instance *instance, const clockwake_probe *probe,
                         hostsim_gap *gap) {
    clockwake_need need = probe->need(&instance->view, wall_us(sim));
    uint16_t binding = binding_of(&sim->memory.clock, instance);
    if (need.seconds == 0 || covered(sim, binding, need.seconds)) return false;
    *gap = (hostsim_gap){.system = instance->system, .binding = binding, .need_s = need.seconds,
                         .wake_s = wake_of(instance, probe), .due_s = drvclock_due(&sim->memory.clock, binding),
                         .now_s = hostsim_second(sim)};
    return true;
}

static bool system_gap(const hostsim *sim, uint16_t system, probe_list list, hostsim_gap *gap) {
    const evplan *plan = &sim->memory.host.plan;
    for (uint16_t number = 0; number < evplan_instance_count(plan, system); number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        const clockwake_probe *probe = instance == NULL ? NULL : probe_of(instance->module, list);
        if (probe == NULL || instance->state == NULL) continue;
        if (!instance_gap(sim, instance, probe, gap)) continue;
        gap->instance = number;
        return true;
    }
    return false;
}

bool hostsim_clock_gap(const hostsim *sim, const hostsim_probe *probes, uint16_t count, hostsim_gap *gap) {
    probe_list list = {.rows = probes, .count = count};
    if (sim == NULL || gap == NULL || !sim->running) return false;
    if (sim->memory.clock.config.mode != DRVCLOCK_ASKED || !evhost_is_open(&sim->memory.host)) return false;
    for (uint16_t system = 0; system < evplan_system_count(&sim->memory.host.plan); system++) {
        if (system_gap(sim, system, list, gap)) return true;
    }
    return false;
}
