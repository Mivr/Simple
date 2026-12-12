#ifndef LIB_DRV_ROOTSLOTS_ROOTSLOTS_H
#define LIB_DRV_ROOTSLOTS_ROOTSLOTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/clock/drvclock.h"
#include "lib/drv/https/https.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/socket/socket.h"
#include "lib/rt/evhost/evhost.h"

enum {
    ROOT_SLOT_CLOCK = 0,
    ROOT_SLOT_CONSOLE,
    ROOT_SLOT_BLOBS,
    ROOT_SLOT_HTTPS,
    ROOT_SLOT_DROP,
    ROOT_SLOT_SOCKET,
    ROOT_SLOTS
};

typedef struct root_wish {
    uint16_t system;
    uint16_t kind;
    uint16_t reply;
    uint16_t reserved;
} root_wish;

typedef struct root_wiring {
    drv drivers[ROOT_SLOTS];
    drv_binding bindings[DRVLOOP_BINDINGS];
    drvclock_binding clocks[DRVCLOCK_BINDINGS];
    https_kinds calls[HTTPS_SYSTEMS];
    blobs_kinds stores[BLOBS_KINDS];
    sock_kinds sockets;
    uint16_t binding_count;
    uint16_t tick_count;
    uint16_t call_count;
    uint16_t store_count;
    uint8_t clock_mode;
} root_wiring;

typedef struct root_asked {
    const https_exchange *exchange;
    https_reply *reply;
} root_asked;

typedef struct root_exchanger {
    void *context;
    https_outcome (*exchange)(void *context, const root_asked *asked);
} root_exchanger;

typedef struct root_counter {
    root_exchanger inner;
    uint32_t exchanges;
    uint32_t reserved;
} root_counter;

typedef struct root_hold {
    const bool *locked;
} root_hold;

typedef bool (*root_wire_fn)(root_wiring *wiring, const ev_system *system, const root_wish *wish);

const ev_entry *root_entry_of(const ev_system *system, uint16_t kind);
bool root_wire_front(root_wiring *wiring, const ev_system *front, uint16_t index);
bool root_wire_socket(root_wiring *wiring, const ev_system *system, const root_wish *wish);
bool root_wire_call(root_wiring *wiring, const ev_system *system, const root_wish *wish);
bool root_wire_store(root_wiring *wiring, const ev_system *system, const root_wish *wish);
bool root_wire_console(root_wiring *wiring, const ev_system *system, const root_wish *wish);
bool root_wire_clock(root_wiring *wiring, const ev_system *system, const root_wish *wish);
bool root_wire_drop(root_wiring *wiring, const ev_system *system, const root_wish *wish);
bool root_clock_misfit(const root_wiring *wiring, uint16_t *system, uint16_t *kind);
bool root_unbound_outlet(const root_wiring *wiring, const ev_application *application, uint16_t *system,
                         uint16_t *kind);

drv root_idle_driver(void);
drv root_drop_driver(uint64_t *dropped);
https_transport root_counter_transport(root_counter *counter, root_exchanger inner);
ports_lock_t root_hold_port(root_hold *hold, const bool *locked);

#endif
