#ifndef SYSTEMS_MONEY_INVOICES_WATCH_WATCH_H
#define SYSTEMS_MONEY_INVOICES_WATCH_WATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    WATCH_INVOICES_CAP = 8192,
    WATCH_INVOICE_WORDS = 128,
    WATCH_PENDING_CAP = 32,
    WATCH_UTC_OFFSET_S = 7200,
    WATCH_RAISES_BYTES = 1552,
    WATCH_STATE_BYTES = 1552
};

enum {
    WATCH_BIND_PAYREQ_ADDED = 3,
    WATCH_BIND_PAYMENT_MARKED = 4,
    WATCH_BIND_CANCEL_RECORDED = 5,
    WATCH_BIND_LEDGER_ADDED = 6,
    WATCH_BIND_LEDGER_VOIDED = 7,
    WATCH_BIND_COUNT = 5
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
    uint32_t wake_s;
    uint32_t reserved;
} watch_raises;

typedef struct watch_state {
    watch_raises raises;
} watch_state;

_Static_assert(sizeof(watch_pending) == 16, "a pending raise is 16 bytes");
_Static_assert(offsetof(watch_raises, pending) == 1024, "watch_raises has no implicit padding");
_Static_assert(offsetof(watch_raises, n_ignored) == 1536, "watch_raises has no implicit padding");
_Static_assert(offsetof(watch_raises, wake_s) == 1544, "watch_raises has no implicit padding");
_Static_assert(sizeof(watch_raises) == WATCH_RAISES_BYTES, "the raise book is 1,552 bytes");
_Static_assert(sizeof(watch_state) == WATCH_STATE_BYTES, "the module state is the raise book");
_Static_assert(WATCH_INVOICE_WORDS * 64 == WATCH_INVOICES_CAP, "every invoice has a bit");
_Static_assert(WATCH_INVOICES_CAP == INVOICES_ID_MAX, "the catalog's invoice ids");

typedef struct watch_world {
    const watch_raises *raises;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_ledger_shared_ledger *ledger;
} watch_world;

extern const ev_module watch_module;
extern const clockwake_probe watch_clock_probe;

bool watch_raised(const watch_raises *raises, uint32_t invoice);
bool watch_waiting(const watch_raises *raises, uint32_t invoice);
clockwake_need watch_need(const watch_world *world, int64_t time_us);
clockwake_need watch_need_view(const ev_view *view, int64_t time_us);

#endif
