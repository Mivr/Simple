#ifndef SYSTEMS_MONEY_BANK_PAYREQ_PAYREQ_H
#define SYSTEMS_MONEY_BANK_PAYREQ_PAYREQ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    PAYREQ_REQUESTS_CAP = 2048,
    PAYREQ_REQUEST_WORDS = 32,
    PAYREQ_NIGHT_FIRST = 10957,
    PAYREQ_NIGHT_LAST = 47481,
    PAYREQ_NIGHT_WORDS = 571,
    PAYREQ_PENDING_CAP = 32,
    PAYREQ_REASON_MAX = 140,
    PAYREQ_REASON_POOL_BYTES = 32768,
    PAYREQ_GAP_LOOKBACK_NIGHTS = 14,
    PAYREQ_UTC_OFFSET_S = 7200,
    PAYREQ_RAISES_BYTES = 5352,
    PAYREQ_REASONS_BYTES = 49160,
    PAYREQ_STATE_BYTES = 54512
};

typedef enum { PAYREQ_REASON_NONE = 0, PAYREQ_REASON_HELD = 1, PAYREQ_REASON_MISSING = 2 } payreq_reason_hold;

typedef struct payreq_pending {
    uint64_t seq;
    uint32_t subject;
    uint16_t kind;
    uint16_t used;
} payreq_pending;

typedef struct payreq_raises {
    uint64_t requests[PAYREQ_REQUEST_WORDS];
    uint64_t nights[PAYREQ_NIGHT_WORDS];
    payreq_pending pending[PAYREQ_PENDING_CAP];
    uint32_t n_ignored;
    uint32_t n_pending_full;
    uint32_t wake_s;
    uint32_t reserved;
} payreq_raises;

typedef struct payreq_reason_slot {
    uint32_t offset;
    uint16_t len;
    uint8_t held;
    uint8_t reserved;
} payreq_reason_slot;

typedef struct payreq_reasons {
    payreq_reason_slot slot[PAYREQ_REQUESTS_CAP];
    char pool[PAYREQ_REASON_POOL_BYTES];
    uint32_t used;
    uint32_t n_refused;
} payreq_reasons;

typedef struct payreq_state {
    payreq_raises raises;
    payreq_reasons reasons;
} payreq_state;

_Static_assert(sizeof(payreq_pending) == 16, "a pending raise is 16 bytes");
_Static_assert(offsetof(payreq_raises, nights) == 256, "payreq_raises has no implicit padding");
_Static_assert(offsetof(payreq_raises, pending) == 4824, "payreq_raises has no implicit padding");
_Static_assert(sizeof(payreq_raises) == PAYREQ_RAISES_BYTES, "the raise book is 5,352 bytes");
_Static_assert(sizeof(payreq_reason_slot) == 8, "a reason slot is 8 bytes");
_Static_assert(offsetof(payreq_reasons, pool) == 16384, "payreq_reasons has no implicit padding");
_Static_assert(sizeof(payreq_reasons) == PAYREQ_REASONS_BYTES, "the reasons are 49,160 bytes");
_Static_assert(sizeof(payreq_state) == PAYREQ_STATE_BYTES, "the module state is 54,512 bytes");
_Static_assert(PAYREQ_NIGHT_WORDS * 64 > PAYREQ_NIGHT_LAST - PAYREQ_NIGHT_FIRST, "every night has a bit");
_Static_assert(PAYREQ_REQUEST_WORDS * 64 == PAYREQ_REQUESTS_CAP, "every request has a bit");
_Static_assert(PAYREQ_REQUESTS_CAP == BANK_REQUESTS_MAX && PAYREQ_REASON_MAX == BANK_REASON_MAX, "the catalog's limits");
_Static_assert(PAYREQ_NIGHT_FIRST == BANK_DAY_MIN && PAYREQ_NIGHT_LAST == BANK_DAY_MAX, "the catalog's nights");

typedef struct payreq_world {
    const payreq_raises *raises;
    const money_bank_bank *bank;
    const money_sales_shared_sales *sales;
} payreq_world;

enum {
    PAYREQ_BIND_RECEIPT_SET = 3,
    PAYREQ_BIND_NIGHT_TOTALS_SET = 4,
    PAYREQ_BIND_NIGHT_TOTALS_DROPPED = 5,
    PAYREQ_BIND_TAKEN_UP_TO = 6,
    PAYREQ_BIND_SALES_REJECTED = 7
};

extern const ev_module payreq_module;
extern const clockwake_probe payreq_clock_probe;
clockwake_need payreq_need(const payreq_world *world, int64_t time_us);
clockwake_need payreq_need_view(const ev_view *view, int64_t time_us);

bool payreq_raised(const payreq_raises *raises, uint16_t kind, uint32_t subject);
bool payreq_waiting(const payreq_raises *raises, uint16_t kind, uint32_t subject);
core_str_t payreq_reason_of(const payreq_reasons *reasons, const money_bank_bank *bank, uint32_t request);
bool payreq_reason_missing(const payreq_reasons *reasons, const money_bank_bank *bank, uint32_t request);

#endif
