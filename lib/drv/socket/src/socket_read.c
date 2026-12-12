#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"
#include "lib/mod/http/catalog/http_catalog.h"

static void read_wall(const sock *driver, edge_frame *frame) {
    ports_wall_time_t now = {0, 0};
    const ports_wall_t *wall = &driver->config.wall;
    frame->now_known = wall->ops->now_utc(wall->ctx, &now) == PORTS_WALL_OK;
    frame->now_utc = frame->now_known ? now.sec : 0;
}

static uint8_t flags_of(const sock *driver, uint32_t index, edge_rc result, uint32_t len) {
    http_refused refused;
    uint8_t flags = (uint8_t)(driver->connections[index].phase & SOCK_PEER_DONE);
    if (result != EDGE_REFUSED || len < sizeof refused) return flags;
    memcpy(&refused, driver->event, sizeof refused);
    return refused.reason == HTTP_REFUSED_FRAME ? (uint8_t)(flags | SOCK_DRAIN_AFTER) : flags;
}

static void pushed(sock *driver, uint32_t index, sock_push result, uint8_t flags) {
    sock_connection *slot = &driver->connections[index];
    uint64_t hold_until = sock_later(sock_now(driver), SOCK_HOLD_MS);
    memset(slot->read, 0, sizeof slot->read);
    memset(driver->event, 0, sizeof driver->event);
    slot->read_len = 0;
    if (result != SOCK_PUSHED && result != SOCK_HELD) {
        sock_drop(driver, index);
        return;
    }
    slot->phase = (uint8_t)(flags | (result == SOCK_PUSHED ? SOCK_PHASE_WAITING : SOCK_PHASE_HELD));
    slot->socket_ms = hold_until;
    slot->deadline_ms = hold_until;
}

static void framed(sock *driver, uint32_t index, edge_rc result, uint32_t len) {
    const sock_kinds *kinds = &driver->config.kinds;
    uint16_t kind = result == EDGE_RECEIVED ? kinds->received_kind : kinds->refused_kind;
    uint8_t flags = flags_of(driver, index, result, len);
    sock_push result_of_push = SOCK_STOPPED;
    if (len >= HTTP_REFUSED_BYTES && len <= SOCK_EVENT_BYTES) {
        result_of_push = sock_push_input(driver, kind, driver->event, len);
    }
    pushed(driver, index, result_of_push, flags);
}

bool sock_frame(sock *driver, uint32_t index, bool peer_done, bool may_hold) {
    sock_connection *slot = &driver->connections[index];
    edge_frame frame = {.bytes = slot->read, .len = slot->read_len, .capacity = SOCK_READ_BYTES, .peer_done = peer_done};
    edge_out out = {.event = driver->event, .capacity = SOCK_EVENT_BYTES, .len = 0};
    bool kept = may_hold && sock_keys_keep(driver, index);
    edge_rc result;
    read_wall(driver, &frame);
    if (peer_done) slot->phase |= SOCK_PEER_DONE;
    result = edge_access_frame(&driver->config.edge, &frame, slot->conn, &out);
    if (result == EDGE_NEED_MORE) {
        sock_keys_forget(driver);
        if (peer_done) sock_drop(driver, index);
        return peer_done;
    }
    if (kept && sock_keys_hold(driver, index, result, out.len)) return true;
    framed(driver, index, result, out.len);
    return true;
}

void sock_read(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    while (sock_state(slot) == SOCK_PHASE_READING) {
        size_t got = 0;
        uint32_t room = SOCK_READ_BYTES - slot->read_len;
        plis_rc_t received;
        if (room == 0) {
            (void)sock_frame(driver, index, false, true);
            return;
        }
        received = plis_recv(driver->config.listener, index, slot->read + slot->read_len, room, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got > room) {
            sock_drop(driver, index);
            return;
        }
        slot->read_len += (uint32_t)got;
        if (sock_frame(driver, index, got == 0, true)) return;
    }
}
