#ifndef TOOLS_PARITY_READSWEEP_READSWEEP_H
#define TOOLS_PARITY_READSWEEP_READSWEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { READSWEEP_IDS = 8192, READSWEEP_ID_BYTES = 40, READSWEEP_ARGUMENT_BYTES = 256, READSWEEP_WINDOW_LONG = 62, READSWEEP_WINDOW_SHORT = 31 };

typedef enum {
    READSWEEP_PEOPLE = 0,
    READSWEEP_EVENTS,
    READSWEEP_RESERVATIONS,
    READSWEEP_FEEDBACK,
    READSWEEP_INVOICES,
    READSWEEP_REQUESTS,
    READSWEEP_PRODUCTS,
    READSWEEP_KINDS
} readsweep_kind;

typedef struct readsweep_list {
    uint32_t count;
    uint32_t dropped;
    char ids[READSWEEP_IDS][READSWEEP_ID_BYTES];
} readsweep_list;

typedef struct readsweep_ids {
    readsweep_list lists[READSWEEP_KINDS];
} readsweep_ids;

typedef struct readsweep_range {
    int32_t first_day;
    int32_t last_day;
} readsweep_range;

typedef bool (*readsweep_emit_fn)(void *context, const char *form, core_str_t arguments);

typedef struct readsweep_sink {
    readsweep_emit_fn emit;
    void *context;
    uint32_t calls;
    bool failed;
} readsweep_sink;

void readsweep_reset(readsweep_ids *ids);
void readsweep_collect(readsweep_ids *ids, core_str_t dump);
bool readsweep_plan(const readsweep_ids *ids, readsweep_range range, readsweep_sink *sink);

#endif
