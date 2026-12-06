#ifndef LIB_MOD_CLOCK_CATALOG_CLOCK_CATALOG_H
#define LIB_MOD_CLOCK_CATALOG_CLOCK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CLOCK_TICK_BYTES = 16, CLOCK_WAKE_BYTES = 8 };

typedef struct clock_tick {
    uint32_t missed;
    uint32_t at_s;
    uint32_t asked_s;
    uint32_t reserved;
} clock_tick;

typedef struct clock_wake {
    uint32_t after_s;
    uint32_t from_s;
} clock_wake;

_Static_assert(sizeof(clock_tick) == CLOCK_TICK_BYTES, "clock_tick is 16 bytes");
_Static_assert(sizeof(clock_wake) == CLOCK_WAKE_BYTES, "clock_wake is 8 bytes");

extern const ev_entry clock_tick_entry;
extern const ev_entry clock_wake_entry;
extern const ev_catalog clock_library;

#endif
