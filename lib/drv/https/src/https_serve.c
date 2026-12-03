#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static uint64_t now_ms(const https *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

static bool start_by_passed(const https *driver, const https_slot *slot) {
    uint32_t waited = (uint32_t)now_ms(driver) - slot->used;
    return waited >= HTTPS_START_BY_MS;
}

static bool wall_unsynced(const https *driver) {
    ports_wall_time_t wall;
    return driver->config.wall.ops->now_utc(driver->config.wall.ctx, &wall) != PORTS_WALL_OK;
}

static void fill_and_exchange(https_call *call) {
    https *driver = call->driver;
    https_filled filled;
    cred_rc filled_rc = https_fill(driver, &call->request, &filled);
    if (filled_rc != CRED_OK) {
        https_wipe(driver->work, sizeof driver->work);
        https_wipe(&driver->index, sizeof driver->index);
        https_line_fill(driver, call->request.host, &filled, filled_rc);
        https_wipe(&filled, sizeof filled);
        (void)https_push_fixed(call, HTTPS_NO_SECRET);
        return;
    }
    https_exchange_once(call, &filled);
    https_wipe(&filled, sizeof filled);
    https_wipe(&driver->index, sizeof driver->index);
}

void https_serve(https *driver, https_slot *slot) {
    https_call call;
    memset(&call, 0, sizeof call);
    call.driver = driver;
    call.slot = slot;
    call.row = (uint8_t)slot->reserved[HTTPS_ROW_FIELD];
    if (!https_request_read(slot->bytes, slot->len, &call.request)) {
        https_line_malformed(driver, slot->system);
        memcpy(&call.request.fixed, slot->bytes, sizeof call.request.fixed);
        (void)https_push_fixed(&call, HTTPS_NO_SECRET);
        return;
    }
    if (start_by_passed(driver, slot) || wall_unsynced(driver)) {
        (void)https_push_fixed(&call, HTTPS_TIMEOUT);
        return;
    }
    fill_and_exchange(&call);
}
