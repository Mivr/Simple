#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_VIEW_CASH_WRITE_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_VIEW_CASH_WRITE_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { VIEW_CASH_WRITE_SHAPE_HEAD = 1, VIEW_CASH_WRITE_SHAPE_LINE = 2, VIEW_CASH_WRITE_SHAPE_TEXT = 3 };

enum {
    VIEW_CASH_WRITE_KEY_NAME = 1,
    VIEW_CASH_WRITE_KEY_NUMBER = 2,
    VIEW_CASH_WRITE_KEY_DAY = 3,
    VIEW_CASH_WRITE_KEY_TIME = 4,
    VIEW_CASH_WRITE_KEY_MONEY = 5,
    VIEW_CASH_WRITE_KEY_TEXT = 6,
    VIEW_CASH_WRITE_KEY_COUNT = 7
};

enum {
    VIEW_CASH_WRITE_FIRST_TOOL = MONEY_TOOL_ADD_CASH_ENTRY,
    VIEW_CASH_WRITE_TOOLS = MONEY_TOOLS,
    VIEW_CASH_WRITE_PAGE_LINES = 128,
    VIEW_CASH_WRITE_COUNTS_COMPARED = 16,
    VIEW_CASH_WRITE_NIGHT_MAX = 84005,
    VIEW_CASH_WRITE_UTC_OFFSET_S = 7200,
    VIEW_CASH_WRITE_DAY_SECONDS = 86400,
    VIEW_CASH_WRITE_TILL_CHANGE_CENTS = 1000,
    VIEW_CASH_WRITE_RECHECK_CENTS = 5000,
    VIEW_CASH_WRITE_NEARLY_FULL_PERCENT = 10,
    VIEW_CASH_WRITE_ENTRY_MAX_CENTS = MONEY_ENTRY_MAX_CENTS,
    VIEW_CASH_WRITE_CENTS_PER_EURO = 100
};

enum {
    VIEW_CASH_WRITE_REASON_BAD_AMOUNT = 3,
    VIEW_CASH_WRITE_REASON_ALREADY_VOIDED = 5,
    VIEW_CASH_WRITE_REASON_NOT_VOIDED = 6,
    VIEW_CASH_WRITE_REASON_ALREADY_REPLACED = 7,
    VIEW_CASH_WRITE_REASON_BEFORE_COUNT = 8,
    VIEW_CASH_WRITE_REASON_COUNT_NOT_LAST = 9,
    VIEW_CASH_WRITE_REASON_NOT_EMPTY = 10,
    VIEW_CASH_WRITE_REASON_FULL = 12,
    VIEW_CASH_WRITE_REASON_TEXTS_FULL = 13
};

typedef struct view_cash_write_scratch {
    money_ledger_shared_view rows[VIEW_CASH_WRITE_PAGE_LINES];
    money_ledger_shared_count_view counts[VIEW_CASH_WRITE_COUNTS_COMPARED];
    uint8_t follows[VIEW_CASH_WRITE_COUNTS_COMPARED];
} view_cash_write_scratch;

_Static_assert(sizeof(view_cash_write_scratch) == 3856, "the view scratch is 3,856 bytes");
_Static_assert(VIEW_CASH_WRITE_FIRST_TOOL == 7, "the writing tools are 7 to 10");
_Static_assert(VIEW_CASH_WRITE_NIGHT_MAX >= MONEY_NIGHT_MAX, "the clamp holds every night of the ledger");

extern const ev_module view_cash_write_module;

#endif
