#ifndef SYSTEMS_MONEY_MONEY_LEDGER_LEDGER_H
#define SYSTEMS_MONEY_MONEY_LEDGER_LEDGER_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    LEDGER_REASON_BAD_FIELD = 1,
    LEDGER_REASON_BAD_NIGHT = 2,
    LEDGER_REASON_BAD_AMOUNT = 3,
    LEDGER_REASON_UNKNOWN = 4,
    LEDGER_REASON_ALREADY_VOIDED = 5,
    LEDGER_REASON_NOT_VOIDED = 6,
    LEDGER_REASON_ALREADY_REPLACED = 7,
    LEDGER_REASON_BEFORE_COUNT = 8,
    LEDGER_REASON_COUNT_NOT_LAST = 9,
    LEDGER_REASON_NOT_EMPTY = 10,
    LEDGER_REASON_IMPORT_CHANGED = 11,
    LEDGER_REASON_FULL = 12,
    LEDGER_REASON_TEXTS_FULL = 13,
    LEDGER_REASON_TEXT_ORDER = 14,
    LEDGER_REASON_TEXT_DONE = 15
};

enum { LEDGER_UTC_OFFSET_S = 7200, LEDGER_PIECES_MAX = 9999 };

_Static_assert(LEDGER_REASON_BAD_FIELD == MONEY_LEDGER_REJECT_BAD_FIELD, "the first reason of the catalog");
_Static_assert(LEDGER_REASON_TEXT_DONE == MONEY_LEDGER_REJECT_TEXT_DONE, "the last reason of the catalog");
_Static_assert(LEDGER_PIECES_MAX == MONEY_PIECES_MAX, "the piece limit of the catalog");

extern const ev_module ledger_module;

#endif
