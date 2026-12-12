#ifndef LIB_MOD_OUTCALL_OUTCALL_H
#define LIB_MOD_OUTCALL_OUTCALL_H

#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { OUTCALL_QUEUE_SLOTS = 16, OUTCALL_QUEUE_SERVICES = 8 };

enum { OUTCALL_PHASE_QUEUED = 1, OUTCALL_PHASE_FLYING = 2 };

enum { OUTCALL_BLOB_OUTCOMES = 5, OUTCALL_BLOB_SOURCE_DRIVER = 1, OUTCALL_SCRATCH_BYTES = 1664 };

enum {
    OUTCALL_QUEUE_START_BY_S = 5,
    OUTCALL_QUEUE_LOST_AFTER_S = 15,
    OUTCALL_QUEUE_WAIT_MAX_S = 35,
    OUTCALL_QUEUE_HOLD_MAX_S = 3600,
    OUTCALL_QUEUE_BUDGET_DEFAULT_MS = 10000,
    OUTCALL_QUEUE_US_PER_MS = 1000,
    OUTCALL_QUEUE_US_PER_S = 1000000
};

typedef struct outcall_slot {
    outcall_want want;
    uint64_t go_seq;
    uint32_t lost_left_s;
    uint32_t hold_s;
    uint8_t phase;
    uint8_t attempts;
    uint8_t repeat;
    uint8_t fresh;
    uint8_t reserved[4];
} outcall_slot;

typedef struct outcall_service {
    uint32_t hold_left_s;
    uint8_t fresh;
    uint8_t reserved[3];
} outcall_service;

typedef struct outcall_calls {
    uint64_t starts;
    uint32_t count;
    uint32_t refused;
    uint32_t strays;
    uint32_t wake_s;
    outcall_service services[OUTCALL_QUEUE_SERVICES];
    outcall_slot slots[OUTCALL_QUEUE_SLOTS];
} outcall_calls;

typedef struct outcall_blobs {
    uint16_t system;
    uint8_t reserved[6];
    uint32_t by_outcome[OUTCALL_BLOB_OUTCOMES];
    uint32_t reserved_tail;
} outcall_blobs;

typedef struct outcall_state {
    outcall_calls calls;
    outcall_blobs blobs;
} outcall_state;

_Static_assert(sizeof(outcall_slot) == 96, "a queue slot is 96 bytes");
_Static_assert(sizeof(outcall_service) == 8, "a service's hold is 8 bytes");
_Static_assert(sizeof(outcall_calls) == 1624, "the queue state is 1,624 bytes");
_Static_assert(sizeof(outcall_blobs) == 32, "the blob counts are 32 bytes");
_Static_assert(sizeof(outcall_state) == 1656, "the queue's state is 1,656 bytes");

extern const ev_module outcall_module;
extern const clockwake_probe outcall_clock_probe;

clockwake_need outcall_need(const outcall_calls *calls, int64_t time_us);
clockwake_need outcall_need_view(const ev_view *view, int64_t time_us);

#endif
