#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/mod/http/catalog/http_catalog.h"

typedef enum { SOCK_ASIDE_QUIET = 0, SOCK_ASIDE_BYTES, SOCK_ASIDE_END, SOCK_ASIDE_GONE } sock_aside;

static const signin_pace *pace_now(const sock *driver) {
    if (driver->config.pace == NULL) return NULL;
    return driver->config.pace(driver->config.pace_context);
}

static bool fetching(const signin_pace *pace) {
    return pace != NULL && pace->in_flight != 0u;
}

static int64_t wall_second(const sock *driver) {
    ports_wall_time_t now = {0, 0};
    const ports_wall_t *wall = &driver->config.wall;
    return wall->ops->now_utc(wall->ctx, &now) == PORTS_WALL_OK ? now.sec : 0;
}

static bool refresh_due(const sock *driver, const signin_pace *pace) {
    int64_t now = wall_second(driver);
    if (pace->fetches == 0u || pace->ok_age_s >= SOCK_KEYS_PERIOD_S) return true;
    return pace->ok_s != 0u && now >= (int64_t)pace->ok_s + SOCK_KEYS_PERIOD_S;
}

static uint32_t held_count(const sock *driver) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        if (sock_state(&driver->connections[index]) == SOCK_PHASE_KEYS) count++;
    }
    return count;
}

static bool may_wait(const sock *driver, const signin_pace *pace) {
    if (pace == NULL || held_count(driver) >= pace->hold_slots) return false;
    return fetching(pace) || refresh_due(driver, pace);
}

bool sock_keys_keep(sock *driver, uint32_t index) {
    const sock_connection *slot = &driver->connections[index];
    if (!may_wait(driver, pace_now(driver)) || slot->read_len > sizeof driver->keep) return false;
    memcpy(driver->keep, slot->read, slot->read_len);
    driver->keep_len = slot->read_len;
    return true;
}

void sock_keys_forget(sock *driver) {
    memset(driver->keep, 0, driver->keep_len);
    driver->keep_len = 0;
}

static bool waits_for_keys(const sock *driver, edge_rc result, uint32_t len) {
    http_received received;
    const caller_check *check = &received.check;
    if (result != EDGE_RECEIVED || len < sizeof received) return false;
    memcpy(&received, driver->event, sizeof received);
    if (check->present != 1u || check->checked != 1u || check->mode != SOCK_MODE_ENFORCE) return false;
    return check->verdict == EDGETOKEN_E_NO_KEYS || check->verdict == EDGETOKEN_E_KID_UNKNOWN;
}

bool sock_keys_hold(sock *driver, uint32_t index, edge_rc result, uint32_t len) {
    sock_connection *slot = &driver->connections[index];
    bool holds = waits_for_keys(driver, result, len);
    if (holds) {
        memcpy(slot->read, driver->keep, driver->keep_len);
        memset(driver->event, 0, sizeof driver->event);
        sock_set_state(slot, SOCK_PHASE_KEYS);
        slot->deadline_ms = sock_later(sock_now(driver), SOCK_KEYS_MS);
        if (fetching(pace_now(driver))) slot->phase |= SOCK_FETCH_SEEN;
    }
    sock_keys_forget(driver);
    return holds;
}

uint64_t sock_keys_due(const sock_connection *slot) {
    uint64_t tick = slot->deadline_ms - SOCK_KEYS_MS + SOCK_KEYS_TICK_MS;
    if (sock_has(slot, SOCK_FETCH_SEEN) || slot->deadline_ms < SOCK_KEYS_MS) return slot->deadline_ms;
    return tick;
}

static sock_aside listen_aside(sock *driver, uint32_t index) {
    size_t got = 0;
    plis_rc_t received = plis_recv(driver->config.listener, index, driver->event, sizeof driver->event, &got);
    if (received == PLIS_AGAIN) return SOCK_ASIDE_QUIET;
    if (received != PLIS_OK || got > sizeof driver->event) return SOCK_ASIDE_GONE;
    memset(driver->event, 0, got);
    return got == 0 ? SOCK_ASIDE_END : SOCK_ASIDE_BYTES;
}

static bool still_open(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    for (uint32_t poll = 0; poll < SOCK_POLL_READS && !sock_has(slot, SOCK_PEER_DONE); poll++) {
        sock_aside heard = listen_aside(driver, index);
        if (heard == SOCK_ASIDE_QUIET) return true;
        if (heard == SOCK_ASIDE_GONE) return false;
        if (heard == SOCK_ASIDE_END) slot->phase |= SOCK_PEER_DONE;
    }
    return true;
}

static bool keeps_waiting(const sock *driver, sock_connection *slot) {
    uint64_t now = sock_now(driver);
    if (fetching(pace_now(driver))) {
        slot->phase |= SOCK_FETCH_SEEN;
        return now < slot->deadline_ms;
    }
    return !sock_has(slot, SOCK_FETCH_SEEN) && now < sock_keys_due(slot);
}

void sock_serve_keys(sock *driver, uint32_t index, const drv_turn *turn) {
    sock_connection *slot = &driver->connections[index];
    if (!still_open(driver, index)) {
        sock_drop(driver, index);
        return;
    }
    if (!sock_reads_now(driver, turn) || keeps_waiting(driver, slot)) return;
    if (sock_has(slot, SOCK_FETCH_SEEN)) slot->phase ^= SOCK_FETCH_SEEN;
    (void)sock_frame(driver, index, sock_has(slot, SOCK_PEER_DONE), false);
}
