#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/clock/drvclock.h"
#include "lib/drv/clock/src/drvclock_internal.h"

static uint32_t delivery_second(drvclock *clock_driver) {
    if (!clock_driver->started) return 0;
    clock_driver->reading_ms = drvclock_reading(clock_driver);
    return drvclock_second_at(clock_driver, clock_driver->reading_ms);
}

static void lower_due(drvclock_state *state, uint32_t due) {
    if (state->due_s == 0 || due < state->due_s) state->due_s = due;
}

static bool take_refusal(drvclock *clock_driver, const evhost_delivery *delivery) {
    uint32_t due;
    if (delivery->head.cause == 0) return true;
    due = drvclock_sum(delivery_second(clock_driver), 1);
    for (uint16_t index = 0; index < clock_driver->config.binding_count; index++) {
        if (clock_driver->bindings[index].system == delivery->system) lower_due(&clock_driver->states[index], due);
    }
    return true;
}

static uint16_t wake_binding(const drvclock *clock_driver, const evhost_delivery *delivery) {
    for (uint16_t index = 0; index < clock_driver->config.binding_count; index++) {
        const drvclock_binding *binding = &clock_driver->bindings[index];
        if (binding->wake_kind == 0 || binding->wake_kind != delivery->head.kind) continue;
        if (binding->system == delivery->system) return index;
    }
    return DRVCLOCK_NO_BINDING;
}

static bool take_wake(drvclock *clock_driver, const evhost_delivery *delivery) {
    uint16_t index = wake_binding(clock_driver, delivery);
    clock_wake wake;
    uint32_t second;
    uint32_t base;
    if (index == DRVCLOCK_NO_BINDING) return false;
    if (delivery->head.len != CLOCK_WAKE_BYTES || delivery->payload == NULL) return false;
    memcpy(&wake, delivery->payload, sizeof wake);
    second = delivery_second(clock_driver);
    base = wake.from_s != 0 && wake.from_s <= second ? wake.from_s : second;
    lower_due(&clock_driver->states[index], drvclock_sum(base, wake.after_s > 1 ? wake.after_s : 1));
    return true;
}

bool drvclock_take(void *self, const evhost_delivery *delivery) {
    drvclock *clock_driver = self;
    if (!drvclock_ready(clock_driver) || delivery == NULL) return false;
    if (delivery->again) return true;
    drvclock_settle(clock_driver);
    if (delivery->head.kind == EV_KIND_STEP_REFUSED) return take_refusal(clock_driver, delivery);
    return take_wake(clock_driver, delivery);
}
