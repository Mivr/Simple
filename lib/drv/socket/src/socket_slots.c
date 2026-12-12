#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"

uint8_t sock_state(const sock_connection *slot) {
    return (uint8_t)(slot->phase & SOCK_STATE_BITS);
}

void sock_set_state(sock_connection *slot, uint8_t state) {
    slot->phase = (uint8_t)((slot->phase & ~SOCK_STATE_BITS) | (state & SOCK_STATE_BITS));
}

bool sock_has(const sock_connection *slot, uint8_t flag) {
    return (slot->phase & flag) != 0;
}

uint64_t sock_now(const sock *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

uint64_t sock_later(uint64_t moment, uint64_t span) {
    return moment > UINT64_MAX - span ? UINT64_MAX : moment + span;
}

bool sock_holding(const sock *driver) {
    return drv_inlet_holding(&driver->inlet);
}

bool sock_reads_now(const sock *driver, const drv_turn *turn) {
    return turn->accept && !sock_holding(driver);
}

uint32_t sock_find(const sock *driver, uint64_t conn) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &driver->connections[index];
        if (sock_state(slot) != SOCK_PHASE_FREE && slot->conn == conn) return index;
    }
    return SOCK_NONE;
}

uint32_t sock_next(const sock *driver, uint64_t after) {
    uint32_t found = SOCK_NONE;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &driver->connections[index];
        uint8_t state = sock_state(slot);
        if (state == SOCK_PHASE_FREE || state >= SOCK_PHASE_NOTICE || slot->conn <= after) continue;
        if (found == SOCK_NONE || slot->conn < driver->connections[found].conn) found = index;
    }
    return found;
}

uint64_t sock_due(const sock_connection *slot) {
    switch (sock_state(slot)) {
    case SOCK_PHASE_READING:
    case SOCK_PHASE_DRAINING:
        return slot->deadline_ms;
    case SOCK_PHASE_KEYS:
        return sock_keys_due(slot);
    case SOCK_PHASE_WAITING:
        return slot->socket_ms;
    case SOCK_PHASE_SENDING:
        if (slot->send_len > 0) return slot->deadline_ms;
        return sock_has(slot, SOCK_LAST_SEEN) ? 0 : slot->socket_ms;
    default:
        return UINT64_MAX;
    }
}

void sock_restart(sock *driver, uint64_t starts) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        uint8_t state = sock_state(&driver->connections[index]);
        if (state != SOCK_PHASE_FREE && state < SOCK_PHASE_NOTICE) (void)plis_close_conn(driver->config.listener, index);
    }
    memset(driver->connections, 0, sizeof driver->connections);
    memset(driver->held, 0, sizeof driver->held);
    memset(driver->event, 0, sizeof driver->event);
    sock_keys_forget(driver);
    driver->inlet = (drv_inlet){.host = driver->config.host, .bytes = driver->held, .capacity = SOCK_EVENT_BYTES};
    driver->starts = starts;
    driver->counter = 0;
}
