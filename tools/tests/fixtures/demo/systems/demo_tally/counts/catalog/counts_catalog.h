#ifndef SYSTEMS_DEMO_TALLY_COUNTS_CATALOG_COUNTS_CATALOG_H
#define SYSTEMS_DEMO_TALLY_COUNTS_CATALOG_COUNTS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    COUNTS_SCOPE = 1,
    COUNTS_ADD = COUNTS_SCOPE * EV_SCOPE_KINDS + 0,
    COUNTS_ADDED = COUNTS_SCOPE * EV_SCOPE_KINDS + 1,
    COUNTS_REFUSED = COUNTS_SCOPE * EV_SCOPE_KINDS + 2,
    COUNTS_ROLL_PRESENT = COUNTS_SCOPE * EV_SCOPE_KINDS + 3
};

enum {
    COUNTS_COUNTERS = 64,
    COUNTS_COUNTER_MAX = 1000,
    COUNTS_LABEL_MAX = 32,
    COUNTS_AMOUNT_LIMIT = 1000,
    COUNTS_TOTAL_LIMIT = 5000,
    COUNTS_ADD_BYTES = 24,
    COUNTS_ADDED_BYTES = 24,
    COUNTS_REFUSED_BYTES = 16
};

enum { COUNTS_REFUSED_FULL = 1, COUNTS_REFUSED_UNKNOWN = 2 };

typedef struct counts_add {
    uint64_t ticket;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[6];
} counts_add;

typedef struct counts_added {
    uint64_t ticket;
    int64_t total;
    uint32_t counter;
    uint32_t reserved;
} counts_added;

typedef struct counts_refused {
    uint64_t ticket;
    uint32_t counter;
    uint16_t reason;
    uint16_t reserved;
} counts_refused;

_Static_assert(sizeof(counts_add) == COUNTS_ADD_BYTES, "counts.add has a 24-byte fixed part");
_Static_assert(offsetof(counts_add, reserved) == 18, "counts_add has no implicit padding");
_Static_assert(sizeof(counts_added) == COUNTS_ADDED_BYTES, "counts.added is 24 bytes");
_Static_assert(sizeof(counts_refused) == COUNTS_REFUSED_BYTES, "counts.refused is 16 bytes");

extern const ev_entry counts_add_entry;
extern const ev_entry counts_added_entry;
extern const ev_entry counts_refused_entry;
extern const ev_catalog counts_catalog;

#endif
