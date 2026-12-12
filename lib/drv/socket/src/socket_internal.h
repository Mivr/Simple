#ifndef LIB_DRV_SOCKET_SRC_SOCKET_INTERNAL_H
#define LIB_DRV_SOCKET_SRC_SOCKET_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/socket/socket.h"

enum {
    SOCK_PHASE_FREE = 0,
    SOCK_PHASE_READING,
    SOCK_PHASE_HELD,
    SOCK_PHASE_WAITING,
    SOCK_PHASE_SENDING,
    SOCK_PHASE_DRAINING,
    SOCK_PHASE_KEYS,
    SOCK_PHASE_NOTICE
};

enum {
    SOCK_STATE_BITS = 0x0F,
    SOCK_PEER_DONE = 0x10,
    SOCK_LAST_SEEN = 0x20,
    SOCK_DRAIN_AFTER = 0x40,
    SOCK_FETCH_SEEN = 0x80
};

enum { SOCK_POLL_READS = 4, SOCK_IDLE_MAX_MS = 1000, SOCK_NONE = SOCK_CONNECTIONS };

enum { SOCK_MODE_ENFORCE = 1 };

typedef enum { SOCK_PUSHED = 0, SOCK_HELD, SOCK_STOPPED, SOCK_BUSY } sock_push;

typedef enum { SOCK_WRITE_DONE = 0, SOCK_WRITE_PROGRESS, SOCK_WRITE_BLOCKED, SOCK_WRITE_FAILED } sock_write;

uint8_t sock_state(const sock_connection *slot);
void sock_set_state(sock_connection *slot, uint8_t state);
bool sock_has(const sock_connection *slot, uint8_t flag);
uint64_t sock_now(const sock *driver);
uint64_t sock_later(uint64_t moment, uint64_t span);
bool sock_holding(const sock *driver);
bool sock_reads_now(const sock *driver, const drv_turn *turn);
uint32_t sock_find(const sock *driver, uint64_t conn);
uint32_t sock_next(const sock *driver, uint64_t after);
uint64_t sock_due(const sock_connection *slot);
uint64_t sock_keys_due(const sock_connection *slot);

sock_push sock_push_input(sock *driver, uint16_t kind, const void *payload, uint32_t len);
bool sock_retry(sock *driver);
void sock_close(sock *driver, uint32_t index, sock_closed_reason reason);
void sock_drop(sock *driver, uint32_t index);
void sock_restart(sock *driver, uint64_t starts);

void sock_read(sock *driver, uint32_t index);
bool sock_frame(sock *driver, uint32_t index, bool peer_done, bool may_hold);
bool sock_keys_keep(sock *driver, uint32_t index);
void sock_keys_forget(sock *driver);
bool sock_keys_hold(sock *driver, uint32_t index, edge_rc result, uint32_t len);
void sock_serve_keys(sock *driver, uint32_t index, const drv_turn *turn);
void sock_accept(sock *driver, const drv_turn *turn);
bool sock_can_accept(const sock *driver, const drv_turn *turn);
void sock_wait(sock *driver, const drv_turn *turn, uint32_t timeout);

void sock_take_send(sock *driver, const evhost_delivery *delivery);
void sock_take_received(sock *driver, const evhost_delivery *delivery);
void sock_take_refusal(sock *driver, const ev_head *head);
sock_write sock_flush(sock *driver, uint32_t index);

void sock_service(sock *driver, uint32_t index, const drv_turn *turn);

#endif
