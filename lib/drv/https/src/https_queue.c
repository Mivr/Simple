#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static bool ports_valid(const https_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    if (config->wall.ops == NULL || config->wall.ops->now_utc == NULL) return false;
    return config->transport.exchange != NULL;
}

static bool same_scope(uint16_t kind, uint16_t other) {
    return kind / EV_SCOPE_KINDS == other / EV_SCOPE_KINDS;
}

static bool row_valid(const https_config *config, uint16_t index) {
    const https_kinds *row = &config->kinds[index];
    if (row->system >= EV_MAX_SYSTEMS || row->reserved != 0) return false;
    if (row->answered_kind == row->stored_kind || !same_scope(row->answered_kind, row->stored_kind)) return false;
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        const https_kinds *before = &config->kinds[earlier];
        if (before->system == row->system && same_scope(before->answered_kind, row->answered_kind)) return false;
    }
    return true;
}

static bool parts_present(const https_config *config) {
    if (config == NULL || config->host == NULL || config->secrets == NULL || config->blobs == NULL) return false;
    return ports_valid(config) && config->kinds != NULL;
}

static bool config_valid(const https_config *config) {
    if (!parts_present(config)) return false;
    if (config->kind_count == 0 || config->kind_count > HTTPS_SYSTEMS) return false;
    for (uint16_t index = 0; index < config->kind_count; index++) {
        if (!row_valid(config, index)) return false;
    }
    return true;
}

bool https_init(https *https_driver, const https_config *config) {
    if (https_driver == NULL) return false;
    https_wipe(https_driver, sizeof *https_driver);
    if (!config_valid(config)) return false;
    https_driver->config = *config;
    https_driver->inlet = (drv_inlet){.host = config->host, .bytes = https_driver->held,
                                      .capacity = (uint32_t)sizeof https_driver->held};
    return true;
}

static bool ready(const https *driver) {
    return driver != NULL && driver->inlet.host != NULL;
}

uint8_t https_row_of(const https *driver, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < driver->config.kind_count; index++) {
        const https_kinds *row = &driver->config.kinds[index];
        if (row->system == system && same_scope(row->answered_kind, kind)) return (uint8_t)index;
    }
    return HTTPS_NO_ROW;
}

static void answer_now(https *driver, uint8_t row, const evhost_delivery *delivery, uint8_t outcome) {
    outcall_answered fixed;
    outcall_request request;
    memcpy(&request, delivery->payload, sizeof request);
    memset(&fixed, 0, sizeof fixed);
    fixed.go_seq = request.go_seq;
    fixed.outcome = outcome;
    fixed.exchanged = outcome == HTTPS_AGAIN ? 1u : 0u;
    if (drv_inlet_holding(&driver->inlet)) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "its answer found another answer held");
        return;
    }
    (void)https_push(driver, row, &fixed, (uint32_t)sizeof fixed);
}

static void enqueue(https *driver, uint8_t row, const evhost_delivery *delivery) {
    https_slot *slot = &driver->queue[(driver->first + driver->count) % HTTPS_QUEUE];
    slot->system = delivery->system;
    slot->reserved[HTTPS_ROW_FIELD] = row;
    slot->len = delivery->head.len;
    slot->used = (uint32_t)driver->config.mono.ops->now_ms(driver->config.mono.ctx);
    memcpy(slot->bytes, delivery->payload, delivery->head.len);
    driver->count++;
}

static bool https_take(void *self, const evhost_delivery *delivery) {
    https *driver = self;
    uint8_t row;
    if (!ready(driver) || delivery == NULL) return false;
    if (delivery->payload == NULL || delivery->head.len < OUTCALL_REQUEST_BYTES || delivery->head.len > HTTPS_REQUEST_MAX) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "it is not an outcall request");
        return true;
    }
    row = https_row_of(driver, delivery->system, delivery->head.kind);
    if (row == HTTPS_NO_ROW) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "no kinds row names its subsystem");
        return true;
    }
    if (delivery->again) answer_now(driver, row, delivery, HTTPS_AGAIN);
    else if (driver->count >= HTTPS_QUEUE) answer_now(driver, row, delivery, HTTPS_BUSY);
    else enqueue(driver, row, delivery);
    return true;
}

static uint32_t https_idle(const void *self) {
    const https *driver = self;
    if (!ready(driver)) return UINT32_MAX;
    return driver->count > 0 || drv_inlet_holding(&driver->inlet) ? 0u : UINT32_MAX;
}

static bool https_busy(const void *self) {
    const https *driver = self;
    return ready(driver) && (driver->count > 0 || drv_inlet_holding(&driver->inlet));
}

static void https_turn(void *self, const drv_turn *turn) {
    https *driver = self;
    https_slot *slot;
    if (!ready(driver) || turn == NULL) return;
    driver->starts = turn->starts;
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED || driver->count == 0) return;
    slot = &driver->queue[driver->first];
    https_serve(driver, slot);
    https_wipe(slot, sizeof *slot);
    driver->first = (uint16_t)((driver->first + 1u) % HTTPS_QUEUE);
    driver->count--;
}

drv https_driver(https *https_driver) {
    return (drv){.self = https_driver, .take = https_take, .idle_ms = https_idle, .turn = https_turn, .busy = https_busy};
}
