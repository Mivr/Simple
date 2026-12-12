#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHANGE_MONTHCHANGE_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHANGE_MONTHCHANGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/monthcheck/monthcheck.h"

enum {
    MONTHCHANGE_CLOSES = 256,
    MONTHCHANGE_RAISED_WORDS = 4800,
    MONTHCHANGE_PENDING_CAP = 8,
    MONTHCHANGE_RAISES_BYTES = 38544,
    MONTHCHANGE_STATE_BYTES = 38544
};

enum {
    MONTHCHANGE_BIND_LEDGER_ADDED = 3, MONTHCHANGE_BIND_LEDGER_VOIDED = 4, MONTHCHANGE_BIND_INVOICE_FILED = 5,
    MONTHCHANGE_BIND_INVOICE_READ = 6, MONTHCHANGE_BIND_INVOICE_CORRECTED = 7, MONTHCHANGE_BIND_INVOICE_MARKED = 8,
    MONTHCHANGE_BIND_INVOICE_PAID = 9, MONTHCHANGE_BIND_RECEIPT_SET = 10, MONTHCHANGE_BIND_NIGHT_TOTALS_SET = 11,
    MONTHCHANGE_BIND_NIGHT_TOTALS_DROPPED = 12, MONTHCHANGE_BIND_TAKEN_UP_TO = 13, MONTHCHANGE_BIND_COUNT = 11
};

typedef struct monthchange_pending {
    uint64_t seq;
    int32_t month;
    uint8_t closes;
    uint8_t used;
    uint16_t reserved;
} monthchange_pending;

typedef struct monthchange_raises {
    uint64_t raised[MONTHCHANGE_RAISED_WORDS];
    monthchange_pending pending[MONTHCHANGE_PENDING_CAP];
    uint32_t n_ignored;
    uint32_t n_pending_full;
    uint32_t wake_s;
    uint32_t reserved;
} monthchange_raises;

typedef struct monthchange_state {
    monthchange_raises raises;
} monthchange_state;

typedef struct monthchange_world {
    const monthchange_raises *raises;
    monthcheck_inputs inputs;
} monthchange_world;

_Static_assert(sizeof(monthchange_pending) == 16, "a pending raise is 16 bytes");
_Static_assert(offsetof(monthchange_raises, pending) == 38400, "monthchange_raises has no implicit padding");
_Static_assert(sizeof(monthchange_raises) == MONTHCHANGE_RAISES_BYTES, "the raise book is 38,544 bytes");
_Static_assert(sizeof(monthchange_state) == MONTHCHANGE_STATE_BYTES, "the module state is the raise book");
_Static_assert(MONTHCHANGE_RAISED_WORDS * 64 == MONTHCHANGE_CLOSES * MONTHCHECK_MONTHS, "a bit per month and close");

extern const ev_module monthchange_module;
extern const clockwake_probe monthchange_clock_probe;

bool monthchange_raised(const monthchange_raises *raises, int32_t month, uint8_t closes);
bool monthchange_waiting(const monthchange_raises *raises, int32_t month, uint8_t closes);
clockwake_need monthchange_need(const monthchange_world *world, int64_t time_us);
clockwake_need monthchange_need_view(const ev_view *view, int64_t time_us);

#endif
