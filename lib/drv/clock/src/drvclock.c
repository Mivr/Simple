#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/clock/drvclock.h"
#include "lib/drv/clock/src/drvclock_internal.h"

static bool ports_valid(const drvclock_config *config) {
    if (config->host == NULL || config->mode > DRVCLOCK_ASKED) return false;
    return config->mono.ops != NULL && config->mono.ops->now_ms != NULL;
}

static bool kinds_valid(const drvclock_binding *binding) {
    if (binding->system >= EV_MAX_SYSTEMS || binding->tick_kind < EV_SCOPE_KINDS) return false;
    if (binding->wake_kind == 0) return true;
    if (binding->wake_kind == binding->tick_kind) return false;
    return binding->wake_kind / EV_SCOPE_KINDS == binding->tick_kind / EV_SCOPE_KINDS;
}

static bool binding_clashes(const drvclock_binding *earlier, const drvclock_binding *binding) {
    if (earlier->system != binding->system) return false;
    if (earlier->tick_kind == binding->tick_kind) return true;
    return binding->wake_kind != 0 && earlier->wake_kind == binding->wake_kind;
}

static bool bindings_valid(const drvclock_config *config) {
    if (config->binding_count > DRVCLOCK_BINDINGS) return false;
    if (config->binding_count > 0 && config->bindings == NULL) return false;
    for (uint16_t index = 0; index < config->binding_count; index++) {
        if (!kinds_valid(&config->bindings[index])) return false;
        for (uint16_t earlier = 0; earlier < index; earlier++) {
            if (binding_clashes(&config->bindings[earlier], &config->bindings[index])) return false;
        }
    }
    return true;
}

bool drvclock_init(drvclock *clock_driver, const drvclock_config *config) {
    if (clock_driver == NULL) return false;
    memset(clock_driver, 0, sizeof *clock_driver);
    clock_driver->front = DRVCLOCK_NO_BINDING;
    if (config == NULL || !ports_valid(config) || !bindings_valid(config)) return false;
    if (config->binding_count > 0)
        memcpy(clock_driver->bindings, config->bindings, config->binding_count * sizeof(drvclock_binding));
    clock_driver->config = *config;
    clock_driver->config.bindings = clock_driver->bindings;
    clock_driver->inlet.host = config->host;
    clock_driver->inlet.bytes = clock_driver->held;
    clock_driver->inlet.capacity = (uint32_t)sizeof clock_driver->held;
    return true;
}

static bool never_busy(const void *self) {
    (void)self;
    return false;
}

drv drvclock_driver(drvclock *clock_driver) {
    drv port = {.self = clock_driver, .take = drvclock_take, .idle_ms = drvclock_idle_ms, .turn = drvclock_turn,
                .busy = never_busy, .inlet = NULL};
    if (clock_driver != NULL) port.inlet = &clock_driver->inlet;
    return port;
}

bool drvclock_ready(const drvclock *clock_driver) {
    return clock_driver != NULL && clock_driver->config.host != NULL;
}

void drvclock_went_in(drvclock_state *state, uint32_t second) {
    state->last_s = second;
    if (state->due_s <= second || !state->ticked) state->due_s = 0;
    state->holding = false;
    state->ticked = true;
}

drvclock_state drvclock_state_of(const drvclock *clock_driver, uint16_t index) {
    drvclock_state state = clock_driver->states[index];
    clock_tick tick;
    if (index != clock_driver->front || clock_driver->inlet.holding) return state;
    memcpy(&tick, clock_driver->held, sizeof tick);
    drvclock_went_in(&state, tick.at_s);
    return state;
}

void drvclock_settle(drvclock *clock_driver) {
    uint16_t front = clock_driver->front;
    if (front == DRVCLOCK_NO_BINDING || clock_driver->inlet.holding) return;
    clock_driver->states[front] = drvclock_state_of(clock_driver, front);
    clock_driver->front = DRVCLOCK_NO_BINDING;
}

uint64_t drvclock_reading(const drvclock *clock_driver) {
    uint64_t reading = clock_driver->config.mono.ops->now_ms(clock_driver->config.mono.ctx);
    return reading > clock_driver->reading_ms ? reading : clock_driver->reading_ms;
}

uint32_t drvclock_second_at(const drvclock *clock_driver, uint64_t reading) {
    uint64_t seconds;
    if (!clock_driver->started || reading <= clock_driver->origin_ms) return 0;
    seconds = (reading - clock_driver->origin_ms) / DRVCLOCK_SECOND_MS;
    return seconds > UINT32_MAX ? UINT32_MAX : (uint32_t)seconds;
}

uint32_t drvclock_sum(uint32_t base, uint32_t seconds) {
    return seconds > UINT32_MAX - base ? UINT32_MAX : base + seconds;
}

static bool binding_known(const drvclock *clock_driver, uint16_t binding) {
    return drvclock_ready(clock_driver) && binding < clock_driver->config.binding_count;
}

uint32_t drvclock_due(const drvclock *clock_driver, uint16_t binding) {
    if (!binding_known(clock_driver, binding)) return 0;
    return drvclock_state_of(clock_driver, binding).due_s;
}

uint32_t drvclock_last(const drvclock *clock_driver, uint16_t binding) {
    if (!binding_known(clock_driver, binding)) return 0;
    return drvclock_state_of(clock_driver, binding).last_s;
}

bool drvclock_holding(const drvclock *clock_driver, uint16_t binding) {
    if (!binding_known(clock_driver, binding)) return false;
    return drvclock_state_of(clock_driver, binding).holding;
}
