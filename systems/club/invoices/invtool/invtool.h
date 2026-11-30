#ifndef INVTOOL_H
#define INVTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/people/people/people.h"

enum {
    INVTOOL_TEXT_BUDGET = 24000,
    INVTOOL_NOT_SHOWN_RESERVE = 128,
    INVTOOL_TOTALS_RESERVE = 4096,
    INVTOOL_GROUPS_CAP = 512,
    INVTOOL_GROUPS_SHOWN = 30,
    INVTOOL_CANDIDATES = 5,
    INVTOOL_FACTS_CAP = 4,
    INVTOOL_NEARLY_FULL_PERCENT = 10,
    INVTOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    uint32_t first;
    uint32_t invoices;
    uint32_t requested;
    uint16_t iban;
    uint16_t reserved;
    int64_t euro_cents;
} invtool_group_t;

typedef struct {
    const invoices_slice_t *invoices;
    const invoices_texts_t *texts;
    const ledger_slice_t *ledger;
    const ledger_texts_t *ledger_texts;
    const people_slice_t *people;
    invoices_requests_t requests;
    club_env_t env;
    uint32_t ids[INVOICES_CAP];
    uint32_t candidates[INVTOOL_CANDIDATES];
    uint32_t reserved;
    invtool_group_t groups[INVTOOL_GROUPS_CAP];
    ev_t facts[INVTOOL_FACTS_CAP];
} invtool_ctx_t;

_Static_assert(sizeof(invtool_group_t) == 24, "invtool_group_t has no implicit padding");
_Static_assert(offsetof(invtool_group_t, euro_cents) == 16, "invtool_group_t has no implicit padding");
_Static_assert(sizeof(invtool_ctx_t) <= INVTOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(INVTOOL_FACTS_CAP >= INVOICES_MAX_EMIT, "every fact of one command is read back");

extern const club_toolset_t invtool_toolset;
#endif
