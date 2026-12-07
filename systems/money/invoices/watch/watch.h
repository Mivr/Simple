#ifndef SYSTEMS_MONEY_INVOICES_WATCH_WATCH_H
#define SYSTEMS_MONEY_INVOICES_WATCH_WATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum {
    WATCH_INVOICES_CAP = 8192,
    WATCH_INVOICE_WORDS = 128,
    WATCH_PENDING_CAP = 32,
    WATCH_UTC_OFFSET_S = 7200,
    WATCH_RAISES_BYTES = 1544,
    WATCH_STATE_BYTES = 1544
};

typedef struct watch_pending {
    uint64_t seq;
    uint32_t invoice;
    uint16_t kind;
    uint16_t used;
} watch_pending;

typedef struct watch_raises {
    uint64_t raised[WATCH_INVOICE_WORDS];
    watch_pending pending[WATCH_PENDING_CAP];
    uint32_t n_ignored;
    uint32_t n_pending_full;
} watch_raises;

typedef struct watch_state {
    watch_raises raises;
} watch_state;

_Static_assert(sizeof(watch_pending) == 16, "a pending raise is 16 bytes");
_Static_assert(offsetof(watch_raises, pending) == 1024, "watch_raises has no implicit padding");
_Static_assert(offsetof(watch_raises, n_ignored) == 1536, "watch_raises has no implicit padding");
_Static_assert(sizeof(watch_raises) == WATCH_RAISES_BYTES, "the raise book is 1,544 bytes");
_Static_assert(sizeof(watch_state) == WATCH_STATE_BYTES, "the module state is the raise book");
_Static_assert(WATCH_INVOICE_WORDS * 64 == WATCH_INVOICES_CAP, "every invoice has a bit");
_Static_assert(WATCH_INVOICES_CAP == INVOICES_ID_MAX, "the catalog's invoice ids");

extern const ev_module watch_module;

bool watch_raised(const watch_raises *raises, uint32_t invoice);
bool watch_waiting(const watch_raises *raises, uint32_t invoice);

#endif
