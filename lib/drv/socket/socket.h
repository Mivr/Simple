#ifndef LIB_DRV_SOCKET_SOCKET_H
#define LIB_DRV_SOCKET_SOCKET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/edge/access/access.h"
#include "lib/io/posix_listen/posix_listen.h"

enum {
    SOCK_CONNECTIONS = 4,
    SOCK_READ_BYTES = 77824,
    SOCK_EVENT_BYTES = 65504,
    SOCK_REQUEST_MS = 10000,
    SOCK_SEND_MS = 10000,
    SOCK_DRAIN_MS = 2000,
    SOCK_HOLD_MS = 110000,
    SOCK_KEYS_MS = 10000,
    SOCK_KEYS_TICK_MS = 2000,
    SOCK_KEYS_PERIOD_S = 3600
};

typedef enum {
    SOCK_CLOSED_SENT = 1,
    SOCK_CLOSED_PEER_GONE,
    SOCK_CLOSED_TIMEOUT,
    SOCK_CLOSED_UNKNOWN,
    SOCK_CLOSED_SEND_FAILED
} sock_closed_reason;

typedef struct sock_kinds {
    uint16_t system;
    uint16_t received_kind;
    uint16_t refused_kind;
    uint16_t closed_kind;
} sock_kinds;

typedef const signin_pace *(*sock_pace_fn)(void *context);

typedef struct sock_config {
    evhost *host;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    edge_access_config edge;
    sock_kinds kinds;
    sock_pace_fn pace;
    void *pace_context;
} sock_config;

typedef struct sock_connection {
    uint64_t conn;
    uint64_t request_seq;
    uint64_t socket_ms;
    uint64_t deadline_ms;
    uint32_t read_len;
    uint32_t send_len;
    uint32_t sent;
    uint8_t phase;
    uint8_t reserved[7];
    unsigned char read[SOCK_READ_BYTES];
    unsigned char send[SOCK_EVENT_BYTES];
} sock_connection;

typedef struct sock {
    sock_config config;
    drv_inlet inlet;
    unsigned char held[SOCK_EVENT_BYTES];
    unsigned char event[SOCK_EVENT_BYTES];
    unsigned char keep[SOCK_READ_BYTES];
    sock_connection connections[SOCK_CONNECTIONS];
    uint64_t starts;
    uint32_t counter;
    uint32_t dropped;
    uint32_t keep_len;
    uint32_t reserved;
} sock;

bool sock_init(sock *socket_driver, const sock_config *config);
bool sock_listen(sock *socket_driver, uint16_t *port);
drv sock_driver(sock *socket_driver);

#endif
