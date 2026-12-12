#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/src/drvloop_internal.h"

static bool ports_valid(const drvloop_config *config) {
    if (config->host == NULL) return false;
    return config->mono.ops != NULL && config->mono.ops->now_ms != NULL;
}

static bool drivers_valid(const drvloop_config *config) {
    if (config->driver_count > DRVLOOP_DRIVERS) return false;
    if (config->driver_count > 0 && config->drivers == NULL) return false;
    for (uint8_t index = 0; index < config->driver_count; index++) {
        const drv *driver = &config->drivers[index];
        if (driver->take == NULL || driver->idle_ms == NULL) return false;
        if (driver->turn == NULL || driver->busy == NULL) return false;
    }
    return true;
}

static bool binding_seen(const drv_binding *bindings, uint16_t count, const drv_binding *binding) {
    for (uint16_t index = 0; index < count; index++) {
        const drv_binding *earlier = &bindings[index];
        if (earlier->system == binding->system && earlier->kind == binding->kind && earlier->driver == binding->driver)
            return true;
    }
    return false;
}

static bool bindings_valid(const drvloop_config *config) {
    if (config->binding_count > DRVLOOP_BINDINGS) return false;
    if (config->binding_count > 0 && config->bindings == NULL) return false;
    for (uint16_t index = 0; index < config->binding_count; index++) {
        const drv_binding *binding = &config->bindings[index];
        if (binding->system >= EV_MAX_SYSTEMS || binding->driver >= config->driver_count) return false;
        if (binding_seen(config->bindings, index, binding)) return false;
    }
    return true;
}

static bool tick_seen(const drv_tick *ticks, uint16_t count, const drv_tick *tick) {
    for (uint16_t index = 0; index < count; index++) {
        if (ticks[index].system == tick->system && ticks[index].kind == tick->kind) return true;
    }
    return false;
}

static bool ticks_valid(const drvloop_config *config) {
    if (config->tick_count > DRVLOOP_TICKS) return false;
    if (config->tick_count > 0 && config->ticks == NULL) return false;
    for (uint16_t index = 0; index < config->tick_count; index++) {
        const drv_tick *tick = &config->ticks[index];
        if (tick->system >= EV_MAX_SYSTEMS || tick_seen(config->ticks, index, tick)) return false;
    }
    return true;
}

static bool config_valid(const drvloop_config *config) {
    if (config == NULL || !ports_valid(config)) return false;
    return drivers_valid(config) && bindings_valid(config) && ticks_valid(config);
}

static void copy_tables(drvloop *loop, const drvloop_config *config) {
    if (config->driver_count > 0) memcpy(loop->drivers, config->drivers, config->driver_count * sizeof(drv));
    if (config->binding_count > 0)
        memcpy(loop->bindings, config->bindings, config->binding_count * sizeof(drv_binding));
    if (config->tick_count > 0) memcpy(loop->ticks, config->ticks, config->tick_count * sizeof(drv_tick));
    loop->config = *config;
    loop->config.drivers = loop->drivers;
    loop->config.bindings = loop->bindings;
    loop->config.ticks = loop->ticks;
}

bool drvloop_init(drvloop *loop, const drvloop_config *config) {
    if (loop == NULL) return false;
    memset(loop, 0, sizeof *loop);
    if (!config_valid(config)) return false;
    copy_tables(loop, config);
    for (uint16_t index = 0; index < DRVLOOP_TICKS; index++) {
        drv_inlet *inlet = &loop->tick_inlets[index];
        inlet->host = config->host;
        inlet->bytes = loop->tick_space[index];
        inlet->capacity = (uint32_t)sizeof loop->tick_space[index];
    }
    loop->next_tick_ms = -1;
    loop->host_rc = EVHOST_OK;
    return true;
}

int64_t drvloop_now(const drvloop *loop) {
    uint64_t reading = loop->config.mono.ops->now_ms(loop->config.mono.ctx);
    return reading > (uint64_t)INT64_MAX ? INT64_MAX : (int64_t)reading;
}

drvloop_rc drvloop_stopped_code(evhost_rc result) {
    if (result == EVHOST_ARG || result == EVHOST_NOT_INPUT || result == EVHOST_INVALID) return DRVLOOP_DRIVER;
    return DRVLOOP_HOST;
}

drvloop_rc drvloop_stop(drvloop *loop, evhost_rc result) {
    loop->stopped = true;
    loop->host_rc = result;
    return drvloop_stopped_code(result);
}

uint32_t drvloop_wait_ms(const drvloop *loop) {
    uint32_t least = DRVLOOP_WAIT_MAX_MS;
    uint32_t tick_wait;
    if (loop == NULL || loop->config.host == NULL || loop->stopped || loop->work_left) return 0;
    if (evhost_has_input(loop->config.host)) return 0;
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        uint32_t idle = driver->idle_ms(driver->self);
        if (idle < least) least = idle;
    }
    tick_wait = drvloop_tick_wait(loop, drvloop_now(loop));
    return tick_wait < least ? tick_wait : least;
}

void drvloop_offer_first(drvloop *loop) {
    drv_inlet *inlet;
    evhost_rc result = EVHOST_OK;
    if (loop->config.driver_count == 0) return;
    inlet = loop->drivers[0].inlet;
    if (inlet == NULL || !inlet->holding) return;
    (void)drvport_resend(inlet, &result);
}

static bool take_bound(const drvloop *loop, const evhost_delivery *delivery) {
    for (uint16_t index = 0; index < loop->config.binding_count; index++) {
        const drv_binding *binding = &loop->bindings[index];
        const drv *driver;
        if (binding->system != delivery->system || binding->kind != delivery->head.kind) continue;
        if (binding->driver >= loop->config.driver_count) return false;
        driver = &loop->drivers[binding->driver];
        if (!driver->take(driver->self, delivery)) return false;
    }
    return true;
}

bool drvloop_deliver(void *context, const evhost_delivery *delivery) {
    drvloop *loop = context;
    if (loop == NULL || delivery == NULL || loop->config.host == NULL) return false;
    if (delivery->system >= EV_MAX_SYSTEMS) return false;
    if (delivery->head.seq <= loop->last_seq[delivery->system]) return true;
    drvloop_offer_held(loop);
    drvloop_offer_first(loop);
    if (!take_bound(loop, delivery)) return false;
    loop->last_seq[delivery->system] = delivery->head.seq;
    return true;
}
