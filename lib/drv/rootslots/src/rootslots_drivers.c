#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootslots/rootslots.h"

static bool idle_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t idle_never(const void *self) {
    (void)self;
    return UINT32_MAX;
}

static void idle_turn(void *self, const drv_turn *turn) {
    (void)self;
    (void)turn;
}

static bool idle_busy(const void *self) {
    (void)self;
    return false;
}

drv root_idle_driver(void) {
    return (drv){.self = NULL, .take = idle_take, .idle_ms = idle_never, .turn = idle_turn, .busy = idle_busy};
}

static bool drop_take(void *self, const evhost_delivery *delivery) {
    uint64_t *dropped = self;
    (void)delivery;
    if (*dropped < UINT64_MAX) (*dropped)++;
    return true;
}

drv root_drop_driver(uint64_t *dropped) {
    drv driver = root_idle_driver();
    driver.self = dropped;
    driver.take = drop_take;
    return driver;
}

static https_outcome counted(void *context, const https_exchange *exchange, https_reply *reply) {
    root_counter *counter = context;
    const https_transport *inner = &counter->inner;
    if (counter->exchanges < UINT32_MAX) counter->exchanges++;
    return inner->exchange(inner->context, exchange, reply);
}

https_transport root_counter_transport(root_counter *counter, https_transport inner) {
    counter->inner = inner;
    counter->exchanges = 0;
    return (https_transport){.context = counter, .exchange = counted};
}

static ports_lock_err_t hold_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    const root_hold *hold = context;
    (void)key;
    (void)deadline_ms;
    return hold->inner.ops->held(hold->inner.ctx) ? PORTS_LOCK_OK : PORTS_LOCK_E_BUSY;
}

static ports_lock_err_t hold_release(void *context) {
    (void)context;
    return PORTS_LOCK_OK;
}

static bool hold_held(void *context) {
    const root_hold *hold = context;
    return hold->inner.ops->held(hold->inner.ctx);
}

static const ports_lock_ops_t HOLD_OPS = {.acquire = hold_acquire, .release = hold_release, .held = hold_held};

ports_lock_t root_hold_port(root_hold *hold, ports_lock_t inner) {
    hold->inner = inner;
    return (ports_lock_t){.ops = &HOLD_OPS, .ctx = hold};
}
