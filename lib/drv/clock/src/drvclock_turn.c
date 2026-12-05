#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/clock/drvclock.h"
#include "lib/drv/clock/src/drvclock_internal.h"

static bool decides(const drvclock *clock_driver, const drvclock_state *state) {
    uint32_t second = clock_driver->now_s;
    if (state->holding) return false;
    if (clock_driver->config.mode == DRVCLOCK_DENSE) return !state->ticked || second > state->last_s;
    return state->due_s != 0 && state->due_s <= second && second > state->last_s;
}

static clock_tick tick_of(const drvclock *clock_driver, const drvclock_state *state) {
    bool dense = clock_driver->config.mode == DRVCLOCK_DENSE;
    uint32_t counted = state->ticked || !dense ? 1u : 0u;
    clock_tick tick = {.missed = clock_driver->now_s - state->last_s - counted, .at_s = clock_driver->now_s,
                       .asked_s = 0, .reserved = 0};
    if (!dense) tick.asked_s = state->holding ? state->asked_s : clock_driver->now_s;
    return tick;
}

static drv_push_rc push_beside(drvclock *clock_driver, const evhost_input *input) {
    evhost_rc result = evhost_push(clock_driver->config.host, input);
    if (result == EVHOST_OK) return DRV_PUSHED;
    if (result == EVHOST_FULL) return DRV_HELD;
    clock_driver->inlet.last_rc = (uint8_t)result;
    evhost_close(clock_driver->config.host);
    return DRV_STOPPED;
}

static drv_push_rc push_tick(drvclock *clock_driver, uint16_t index, const clock_tick *tick) {
    evhost_input input = {.system = clock_driver->bindings[index].system,
                          .kind = clock_driver->bindings[index].tick_kind, .len = (uint32_t)sizeof *tick,
                          .payload = tick};
    drv_push_rc result;
    if (clock_driver->front != index && clock_driver->inlet.holding) return push_beside(clock_driver, &input);
    if (clock_driver->front == index) {
        memcpy(clock_driver->held, tick, sizeof *tick);
        result = drv_inlet_retry(&clock_driver->inlet);
    } else {
        result = drv_inlet_push(&clock_driver->inlet, &input);
    }
    clock_driver->front = result == DRV_HELD ? index : DRVCLOCK_NO_BINDING;
    return result;
}

static void offer(drvclock *clock_driver, uint16_t index) {
    drvclock_state *state = &clock_driver->states[index];
    clock_tick tick = tick_of(clock_driver, state);
    drv_push_rc result = push_tick(clock_driver, index, &tick);
    if (result == DRV_PUSHED) {
        drvclock_went_in(state, clock_driver->now_s);
    } else if (result == DRV_HELD) {
        if (!state->holding) state->asked_s = clock_driver->now_s;
        state->holding = true;
    } else {
        clock_driver->stopped = true;
    }
}

static void turn_second(drvclock *clock_driver) {
    clock_driver->reading_ms = drvclock_reading(clock_driver);
    if (!clock_driver->started) clock_driver->origin_ms = clock_driver->reading_ms;
    clock_driver->started = true;
    clock_driver->now_s = drvclock_second_at(clock_driver, clock_driver->reading_ms);
}

void drvclock_turn(void *self, const drv_turn *turn) {
    drvclock *clock_driver = self;
    uint16_t first = DRVCLOCK_NO_BINDING;
    (void)turn;
    if (!drvclock_ready(clock_driver) || clock_driver->stopped) return;
    drvclock_settle(clock_driver);
    turn_second(clock_driver);
    if (clock_driver->front != DRVCLOCK_NO_BINDING) {
        first = clock_driver->front;
        offer(clock_driver, first);
    }
    for (uint16_t index = 0; index < clock_driver->config.binding_count && !clock_driver->stopped; index++) {
        drvclock_state *state = &clock_driver->states[index];
        if (index != first && (state->holding || decides(clock_driver, state))) offer(clock_driver, index);
    }
}

static uint32_t acting_second(const drvclock *clock_driver, const drvclock_state *state, uint32_t second) {
    if (state->holding) return drvclock_sum(second, 1);
    if (clock_driver->config.mode == DRVCLOCK_DENSE) return state->ticked ? drvclock_sum(state->last_s, 1) : 0;
    if (state->due_s == 0) return UINT32_MAX;
    return state->due_s > state->last_s ? state->due_s : drvclock_sum(state->last_s, 1);
}

static uint32_t wait_until(const drvclock *clock_driver, uint32_t second, uint64_t reading) {
    uint64_t span = (uint64_t)second * DRVCLOCK_SECOND_MS;
    uint64_t start = span > UINT64_MAX - clock_driver->origin_ms ? UINT64_MAX : clock_driver->origin_ms + span;
    if (start <= reading) return 0;
    return start - reading > UINT32_MAX ? UINT32_MAX : (uint32_t)(start - reading);
}

uint32_t drvclock_idle_ms(const void *self) {
    const drvclock *clock_driver = self;
    uint64_t reading;
    uint32_t second;
    uint32_t least = UINT32_MAX;
    if (!drvclock_ready(clock_driver) || clock_driver->stopped) return UINT32_MAX;
    if (!clock_driver->started) return 0;
    reading = drvclock_reading(clock_driver);
    second = drvclock_second_at(clock_driver, reading);
    for (uint16_t index = 0; index < clock_driver->config.binding_count; index++) {
        drvclock_state state = drvclock_state_of(clock_driver, index);
        uint32_t acting = acting_second(clock_driver, &state, second);
        least = acting < least ? acting : least;
    }
    return least == UINT32_MAX ? UINT32_MAX : wait_until(clock_driver, least, reading);
}
