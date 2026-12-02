#ifndef LIB_MOD_OUTCALL_OUTCALL_H
#define LIB_MOD_OUTCALL_OUTCALL_H

#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { OUTCALL_QUEUE_SLOTS = 16, OUTCALL_QUEUE_SERVICES = 8 };

enum {
    OUTCALL_QUEUE_START_BY_US = 5000000,
    OUTCALL_QUEUE_LOST_AFTER_US = 15000000,
    OUTCALL_QUEUE_WAIT_MAX_US = 35000000,
    OUTCALL_QUEUE_BUDGET_DEFAULT_MS = 10000,
    OUTCALL_QUEUE_US_PER_MS = 1000,
    OUTCALL_QUEUE_US_PER_S = 1000000
};

enum { OUTCALL_PHASE_QUEUED = 1, OUTCALL_PHASE_FLYING = 2 };

typedef struct {
    outcall_want want;
    uint64_t go_seq;
    int64_t lost_at_us;
    uint8_t phase;
    uint8_t attempts;
    uint8_t anchored;
    uint8_t reserved[5];
} outcall_slot;

typedef struct {
    int64_t backoff_until_us;
    uint32_t backoff_pending_s;
    uint8_t backing;
    uint8_t reserved[3];
} outcall_service;

typedef struct {
    uint64_t starts;
    uint32_t count;
    uint32_t refused;
    uint32_t strays;
    uint32_t reserved;
    outcall_service services[OUTCALL_QUEUE_SERVICES];
    outcall_slot slots[OUTCALL_QUEUE_SLOTS];
} outcall_calls;

typedef struct {
    outcall_calls calls;
} outcall_state;

_Static_assert(sizeof(outcall_slot) == 96, "a queue slot is 96 bytes");
_Static_assert(sizeof(outcall_service) == 16, "a service's pace is 16 bytes");
_Static_assert(sizeof(outcall_calls) == 1688, "the queue state is 1,688 bytes");

extern const ev_module outcall_module;

#endif
