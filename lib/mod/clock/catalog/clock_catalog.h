#ifndef LIB_MOD_CLOCK_CATALOG_CLOCK_CATALOG_H
#define LIB_MOD_CLOCK_CATALOG_CLOCK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CLOCK_TICK_BYTES = 8 };

typedef struct {
    uint32_t missed;
    uint32_t reserved;
} clock_tick;

_Static_assert(sizeof(clock_tick) == CLOCK_TICK_BYTES, "clock_tick is 8 bytes");

extern const ev_entry clock_tick_entry;
extern const ev_catalog clock_library;

#endif
