#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"

static bool kinds_sound(const sock_kinds *kinds) {
    if (kinds->system >= EV_MAX_SYSTEMS) return false;
    if (kinds->received_kind <= EV_KIND_STARTED || kinds->refused_kind <= EV_KIND_STARTED) return false;
    if (kinds->closed_kind <= EV_KIND_STARTED) return false;
    return kinds->received_kind != kinds->refused_kind && kinds->received_kind != kinds->closed_kind &&
           kinds->refused_kind != kinds->closed_kind;
}

static bool config_sound(const sock_config *config) {
    if (config->host == NULL || config->listener == NULL) return false;
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    if (config->wall.ops == NULL || config->wall.ops->now_utc == NULL) return false;
    return kinds_sound(&config->kinds);
}

bool sock_init(sock *socket_driver, const sock_config *config) {
    if (socket_driver == NULL) return false;
    memset(socket_driver, 0, sizeof *socket_driver);
    if (config == NULL || !config_sound(config)) return false;
    socket_driver->config = *config;
    socket_driver->inlet = (drv_inlet){.host = config->host, .bytes = socket_driver->held, .capacity = SOCK_EVENT_BYTES};
    return true;
}

bool sock_listen(sock *socket_driver, uint16_t *port) {
    if (socket_driver == NULL || port == NULL || socket_driver->config.host == NULL) return false;
    return plis_listen(socket_driver->config.listener, port) == PLIS_OK;
}

static bool take_delivery(void *self, const evhost_delivery *delivery) {
    sock *driver = self;
    if (driver == NULL || delivery == NULL || driver->config.host == NULL) return true;
    if (delivery->again || delivery->system != driver->config.kinds.system) return true;
    if (delivery->head.kind == EV_KIND_STEP_REFUSED) {
        sock_take_refusal(driver, &delivery->head);
    } else if (delivery->head.kind == driver->config.kinds.received_kind ||
               delivery->head.kind == driver->config.kinds.refused_kind) {
        sock_take_received(driver, delivery);
    } else {
        sock_take_send(driver, delivery);
    }
    return true;
}

static uint32_t idle_for(const void *self) {
    const sock *driver = self;
    uint64_t nearest = UINT64_MAX;
    uint64_t now;
    if (driver == NULL || driver->config.host == NULL) return SOCK_IDLE_MAX_MS;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        uint64_t due = sock_due(&driver->connections[index]);
        nearest = due < nearest ? due : nearest;
    }
    now = sock_now(driver);
    if (nearest <= now) return 0;
    return nearest - now < SOCK_IDLE_MAX_MS ? (uint32_t)(nearest - now) : SOCK_IDLE_MAX_MS;
}

static bool never_busy(const void *self) {
    (void)self;
    return false;
}

static void charge(sock *driver, uint32_t away_ms) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        sock_connection *slot = &driver->connections[index];
        uint8_t state = sock_state(slot);
        if (state == SOCK_PHASE_READING || (state >= SOCK_PHASE_WAITING && state <= SOCK_PHASE_DRAINING)) {
            slot->deadline_ms = sock_later(slot->deadline_ms, away_ms);
            slot->socket_ms = sock_later(slot->socket_ms, away_ms);
        }
    }
}

static uint64_t activity(const sock *driver) {
    uint64_t mixed = driver->counter;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &driver->connections[index];
        mixed = mixed * 1099511628211u ^ slot->conn ^ ((uint64_t)slot->phase << 56);
        mixed = mixed * 1099511628211u ^ slot->read_len ^ ((uint64_t)slot->send_len << 32);
        mixed = mixed * 1099511628211u ^ slot->sent;
    }
    return mixed ^ (sock_holding(driver) ? 1u : 0u);
}

static void pass(sock *driver, const drv_turn *turn) {
    uint64_t after = 0;
    for (uint32_t index = sock_next(driver, after); index < SOCK_NONE; index = sock_next(driver, after)) {
        after = driver->connections[index].conn;
        sock_service(driver, index, turn);
    }
    sock_accept(driver, turn);
}

static void carry(sock *driver, const drv_turn *turn, uint64_t began) {
    uint64_t now = sock_now(driver);
    uint64_t elapsed = now > began ? now - began : 0;
    bool reading = sock_reads_now(driver, turn);
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        sock_connection *slot = &driver->connections[index];
        uint8_t state = sock_state(slot);
        if (state == SOCK_PHASE_READING && !reading) slot->deadline_ms = sock_later(slot->deadline_ms, elapsed);
        if (turn->low_space && (state == SOCK_PHASE_WAITING || state == SOCK_PHASE_SENDING)) {
            slot->socket_ms = sock_later(slot->socket_ms, elapsed);
        }
    }
}

static void rest(sock *driver, const drv_turn *turn, uint64_t began) {
    uint32_t timeout = idle_for(driver);
    timeout = turn->wait_ms < timeout ? turn->wait_ms : timeout;
    if (timeout == 0) return;
    sock_wait(driver, turn, timeout);
    carry(driver, turn, began);
    pass(driver, turn);
}

static void turn_driver(void *self, const drv_turn *turn) {
    sock *driver = self;
    uint64_t before;
    uint64_t began;
    if (driver == NULL || turn == NULL || driver->config.host == NULL) return;
    before = activity(driver);
    if (turn->starts != driver->starts) sock_restart(driver, turn->starts);
    if (!sock_retry(driver)) return;
    charge(driver, turn->away_ms);
    began = sock_now(driver);
    pass(driver, turn);
    if (activity(driver) != before || (sock_holding(driver) && !turn->low_space)) return;
    rest(driver, turn, began);
}

drv sock_driver(sock *socket_driver) {
    return (drv){.self = socket_driver, .take = take_delivery, .idle_ms = idle_for, .turn = turn_driver, .busy = never_busy};
}
