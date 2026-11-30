#ifndef LEDGERTOOL_H
#define LEDGERTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/people/people/people.h"

enum {
    LEDGERTOOL_TEXT_BUDGET = 24000,
    LEDGERTOOL_NOT_SHOWN_RESERVE = 128,
    LEDGERTOOL_PAGE_LINES = 128,
    LEDGERTOOL_COUNTS_COMPARED = 16,
    LEDGERTOOL_RANGE_MAX_NIGHTS = 366,
    LEDGERTOOL_DEFAULT_NIGHTS = 7,
    LEDGERTOOL_FACTS_CAP = 4,
    LEDGERTOOL_TILL_CHANGE_CENTS = 1000,
    LEDGERTOOL_RECHECK_CENTS = 5000,
    LEDGERTOOL_NEARLY_FULL_PERCENT = 10,
    LEDGERTOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    const ledger_slice_t *ledger;
    const ledger_texts_t *texts;
    const sales_slice_t *sales;
    const people_slice_t *people;
    club_env_t env;
    ledger_view_t views[LEDGERTOOL_PAGE_LINES];
    ledger_count_view_t counts_before[LEDGERTOOL_COUNTS_COMPARED];
    ledger_count_view_t counts_after[LEDGERTOOL_COUNTS_COMPARED];
    ledger_totals_t totals;
    ev_t facts[LEDGERTOOL_FACTS_CAP];
    char note[LEDGER_NOTE_MAX];
} ledgertool_ctx_t;

_Static_assert(sizeof(ledgertool_ctx_t) <= LEDGERTOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(LEDGERTOOL_FACTS_CAP >= LEDGER_MAX_EMIT, "every fact of one command is read back");
_Static_assert(LEDGERTOOL_RECHECK_CENTS > LEDGERTOOL_TILL_CHANGE_CENTS, "the variance bands are ordered");

extern const club_toolset_t ledgertool_toolset;
#endif
