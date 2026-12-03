#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/socket/src/socket_internal.h"

static bool slot_free(const sock *driver) {
    bool found = false;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        uint8_t state = sock_state(&driver->connections[index]);
        if (state >= SOCK_PHASE_NOTICE) return false;
        found = found || state == SOCK_PHASE_FREE;
    }
    return found;
}

bool sock_can_accept(const sock *driver, const drv_turn *turn) {
    if (!turn->accept || turn->low_space || sock_holding(driver)) return false;
    return driver->counter < UINT32_MAX && driver->starts != 0 && slot_free(driver);
}

static bool open_slot(sock *driver, uint32_t handle) {
    sock_connection *slot;
    uint64_t until;
    if (handle >= SOCK_CONNECTIONS || sock_state(&driver->connections[handle]) != SOCK_PHASE_FREE) {
        (void)plis_close_conn(driver->config.listener, handle);
        return false;
    }
    slot = &driver->connections[handle];
    until = sock_later(sock_now(driver), SOCK_REQUEST_MS);
    driver->counter++;
    slot->conn = driver->starts << 32 | driver->counter;
    slot->phase = SOCK_PHASE_READING;
    slot->deadline_ms = until;
    slot->socket_ms = until;
    return true;
}

void sock_accept(sock *driver, const drv_turn *turn) {
    uint32_t handle = 0;
    while (sock_can_accept(driver, turn) && plis_accept(driver->config.listener, &handle) == PLIS_OK) {
        if (!open_slot(driver, handle)) return;
        sock_service(driver, handle, turn);
    }
}

static bool wants(const sock *driver, const drv_turn *turn, const sock_connection *slot, bool writing) {
    uint8_t state = sock_state(slot);
    if (writing) return state == SOCK_PHASE_SENDING && slot->send_len > 0;
    if (state == SOCK_PHASE_READING) return sock_reads_now(driver, turn);
    if (state == SOCK_PHASE_WAITING) return !sock_has(slot, SOCK_PEER_DONE);
    return state == SOCK_PHASE_DRAINING;
}

static uint32_t slot_where(const sock *driver, const drv_turn *turn, bool writing) {
    uint32_t index = sock_next(driver, 0);
    while (index < SOCK_NONE && !wants(driver, turn, &driver->connections[index], writing)) {
        index = sock_next(driver, driver->connections[index].conn);
    }
    return index;
}

void sock_wait(sock *driver, const drv_turn *turn, uint32_t timeout) {
    uint32_t index = slot_where(driver, turn, true);
    if (index < SOCK_NONE) {
        (void)plis_wait_conn(driver->config.listener, index, PLIS_WRITABLE, timeout);
        return;
    }
    if (!sock_can_accept(driver, turn)) index = slot_where(driver, turn, false);
    if (index < SOCK_NONE) {
        (void)plis_wait_conn(driver->config.listener, index, PLIS_READABLE, timeout);
        return;
    }
    (void)plis_wait(driver->config.listener, timeout);
}
