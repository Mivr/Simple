#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_COUNTER_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_COUNTER_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

typedef struct counter_totals {
    int64_t total[COUNTS_COUNTERS];
    uint64_t changes;
} counter_totals;

typedef struct counter_state {
    counter_totals totals;
} counter_state;

_Static_assert(sizeof(counter_totals) == 520, "the totals state is 520 bytes");

extern const ev_module counter_module;

#endif
