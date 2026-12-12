#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"

typedef enum { SOCK_HEARD_NOTHING = 0, SOCK_HEARD_BYTES, SOCK_HEARD_END, SOCK_HEARD_ERROR } sock_heard;

static sock_heard listen_once(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    size_t got = 0;
    plis_rc_t received = plis_recv(driver->config.listener, index, slot->read, sizeof slot->read, &got);
    if (received == PLIS_AGAIN) return SOCK_HEARD_NOTHING;
    if (received != PLIS_OK || got > sizeof slot->read) return SOCK_HEARD_ERROR;
    memset(slot->read, 0, got);
    return got == 0 ? SOCK_HEARD_END : SOCK_HEARD_BYTES;
}

static void serve_reading(sock *driver, uint32_t index, const drv_turn *turn) {
    if (sock_now(driver) >= driver->connections[index].deadline_ms) {
        sock_drop(driver, index);
        return;
    }
    if (sock_reads_now(driver, turn)) sock_read(driver, index);
}

static void serve_waiting(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    if (sock_now(driver) >= slot->socket_ms) {
        sock_close(driver, index, SOCK_CLOSED_TIMEOUT);
        return;
    }
    for (uint32_t poll = 0; poll < SOCK_POLL_READS && !sock_has(slot, SOCK_PEER_DONE); poll++) {
        sock_heard heard = listen_once(driver, index);
        if (heard == SOCK_HEARD_NOTHING) return;
        if (heard == SOCK_HEARD_END) slot->phase |= SOCK_PEER_DONE;
        if (heard == SOCK_HEARD_ERROR) {
            sock_close(driver, index, SOCK_CLOSED_PEER_GONE);
            return;
        }
    }
}

static void serve_draining(sock *driver, uint32_t index) {
    for (uint32_t poll = 0; poll < SOCK_POLL_READS; poll++) {
        sock_heard heard = SOCK_HEARD_END;
        if (sock_now(driver) < driver->connections[index].deadline_ms) heard = listen_once(driver, index);
        if (heard == SOCK_HEARD_NOTHING) return;
        if (heard != SOCK_HEARD_BYTES) {
            sock_close(driver, index, SOCK_CLOSED_SENT);
            return;
        }
    }
}

static void finish(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    if (sock_has(slot, SOCK_DRAIN_AFTER) && !sock_has(slot, SOCK_PEER_DONE)) {
        sock_set_state(slot, SOCK_PHASE_DRAINING);
        slot->deadline_ms = sock_later(sock_now(driver), SOCK_DRAIN_MS);
        serve_draining(driver, index);
        return;
    }
    sock_close(driver, index, SOCK_CLOSED_SENT);
}

static void serve_sending(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    sock_write written = sock_flush(driver, index);
    uint64_t now = sock_now(driver);
    if (written == SOCK_WRITE_FAILED || (slot->send_len > 0 && now >= slot->deadline_ms)) {
        sock_close(driver, index, SOCK_CLOSED_SEND_FAILED);
    } else if (slot->send_len == 0 && sock_has(slot, SOCK_LAST_SEEN)) {
        finish(driver, index);
    } else if (slot->send_len == 0 && now >= slot->socket_ms) {
        sock_close(driver, index, SOCK_CLOSED_TIMEOUT);
    }
}

void sock_service(sock *driver, uint32_t index, const drv_turn *turn) {
    uint8_t state = sock_state(&driver->connections[index]);
    if (state == SOCK_PHASE_KEYS) sock_serve_keys(driver, index, turn);
    switch (state) {
    case SOCK_PHASE_READING:
        serve_reading(driver, index, turn);
        break;
    case SOCK_PHASE_WAITING:
        serve_waiting(driver, index);
        break;
    case SOCK_PHASE_SENDING:
        serve_sending(driver, index);
        break;
    case SOCK_PHASE_DRAINING:
        serve_draining(driver, index);
        break;
    default:
        break;
    }
}
