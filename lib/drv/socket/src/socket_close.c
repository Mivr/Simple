#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"
#include "lib/mod/http/catalog/http_catalog.h"

static const uint8_t catalog_reasons[] = {
    [SOCK_CLOSED_SENT] = HTTP_CLOSED_SENT,       [SOCK_CLOSED_PEER_GONE] = HTTP_CLOSED_PEER_GONE,
    [SOCK_CLOSED_TIMEOUT] = HTTP_CLOSED_TIMEOUT, [SOCK_CLOSED_UNKNOWN] = HTTP_CLOSED_UNKNOWN,
    [SOCK_CLOSED_SEND_FAILED] = HTTP_CLOSED_SEND_FAILED,
};

sock_push sock_push_input(sock *driver, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = driver->config.kinds.system, .kind = kind, .len = len, .payload = payload};
    if (sock_holding(driver)) return SOCK_BUSY;
    switch (drv_inlet_push(&driver->inlet, &input)) {
    case DRV_PUSHED:
        return SOCK_PUSHED;
    case DRV_HELD:
        return SOCK_HELD;
    default:
        return SOCK_STOPPED;
    }
}

static sock_push push_closed(sock *driver, uint64_t conn, uint32_t sent, sock_closed_reason reason) {
    http_closed record;
    memset(&record, 0, sizeof record);
    record.conn = conn;
    record.sent = sent;
    record.reason = catalog_reasons[reason];
    return sock_push_input(driver, driver->config.kinds.closed_kind, &record, sizeof record);
}

static void free_slot(sock_connection *slot) {
    memset(slot, 0, sizeof *slot);
}

static void notify(sock *driver, uint32_t index, sock_closed_reason reason) {
    sock_connection *slot = &driver->connections[index];
    if (push_closed(driver, slot->conn, slot->sent, reason) == SOCK_BUSY) {
        slot->phase = (uint8_t)(SOCK_PHASE_NOTICE + reason - SOCK_CLOSED_SENT);
        return;
    }
    free_slot(slot);
}

static bool flush_notice(sock *driver, sock_connection *slot) {
    sock_closed_reason reason = (sock_closed_reason)(sock_state(slot) - SOCK_PHASE_NOTICE + SOCK_CLOSED_SENT);
    sock_push pushed = push_closed(driver, slot->conn, slot->sent, reason);
    if (pushed == SOCK_BUSY) return false;
    free_slot(slot);
    return pushed == SOCK_PUSHED;
}

static void flush_notices(sock *driver) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        sock_connection *slot = &driver->connections[index];
        if (sock_state(slot) >= SOCK_PHASE_NOTICE && !flush_notice(driver, slot)) return;
    }
}

static void release_held(sock *driver) {
    uint64_t hold_until = sock_later(sock_now(driver), SOCK_HOLD_MS);
    memset(driver->held, 0, sizeof driver->held);
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        sock_connection *slot = &driver->connections[index];
        if (sock_state(slot) != SOCK_PHASE_HELD) continue;
        sock_set_state(slot, SOCK_PHASE_WAITING);
        slot->socket_ms = hold_until;
        slot->deadline_ms = hold_until;
    }
}

bool sock_retry(sock *driver) {
    drv_push_rc retried;
    if (!sock_holding(driver)) {
        flush_notices(driver);
        return true;
    }
    retried = drv_inlet_retry(&driver->inlet);
    if (retried == DRV_STOPPED) return false;
    if (retried == DRV_HELD) return true;
    release_held(driver);
    flush_notices(driver);
    return true;
}

void sock_closed_unknown(sock *driver, uint64_t conn) {
    (void)push_closed(driver, conn, 0, SOCK_CLOSED_UNKNOWN);
}

static void close_socket(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    (void)plis_close_conn(driver->config.listener, index);
    memset(slot->read, 0, sizeof slot->read);
    memset(slot->send, 0, sizeof slot->send);
    slot->read_len = 0;
    slot->send_len = 0;
}

void sock_close(sock *driver, uint32_t index, sock_closed_reason reason) {
    close_socket(driver, index);
    notify(driver, index, reason);
}

void sock_drop(sock *driver, uint32_t index) {
    close_socket(driver, index);
    free_slot(&driver->connections[index]);
}
