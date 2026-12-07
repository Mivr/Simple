#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_VIEW_CASH_BOOKS_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_VIEW_CASH_BOOKS_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum { VIEW_CASH_BOOKS_SHAPE_HEAD = 1, VIEW_CASH_BOOKS_SHAPE_LINE = 2, VIEW_CASH_BOOKS_SHAPE_TEXT = 3 };

enum {
    VIEW_CASH_BOOKS_KEY_TEXT = 1,
    VIEW_CASH_BOOKS_KEY_DATE = 2,
    VIEW_CASH_BOOKS_KEY_TIME = 3,
    VIEW_CASH_BOOKS_KEY_ID = 4,
    VIEW_CASH_BOOKS_KEY_AMOUNT = 5,
    VIEW_CASH_BOOKS_KEY_BALANCE = 6,
    VIEW_CASH_BOOKS_KEY_DIFFERENCE = 7,
    VIEW_CASH_BOOKS_KEY_NAME = 8,
    VIEW_CASH_BOOKS_KEY_PERSON = 9,
    VIEW_CASH_BOOKS_KEY_NUMBER = 10,
    VIEW_CASH_BOOKS_KEY_NOTE = 11,
    VIEW_CASH_BOOKS_KEY_PARTY = 12,
    VIEW_CASH_BOOKS_KEY_REASON = 13,
    VIEW_CASH_BOOKS_KEY_KIND = 14,
    VIEW_CASH_BOOKS_KEY_CATEGORY = 15,
    VIEW_CASH_BOOKS_KEY_OFFSET = 16
};

enum {
    VIEW_CASH_BOOKS_TEXT_BUDGET = 24000,
    VIEW_CASH_BOOKS_NOT_SHOWN_RESERVE = 128,
    VIEW_CASH_BOOKS_PAGE_LINES = 128,
    VIEW_CASH_BOOKS_COUNTS_COMPARED = 16,
    VIEW_CASH_BOOKS_RANGE_NIGHTS = 366,
    VIEW_CASH_BOOKS_TILL_CHANGE_CENTS = 1000,
    VIEW_CASH_BOOKS_RECHECK_CENTS = 5000,
    VIEW_CASH_BOOKS_NEARLY_FULL_PERCENT = 10,
    VIEW_CASH_BOOKS_UTC_OFFSET_S = 7200,
    VIEW_CASH_BOOKS_LAST_DAY = 84005,
    VIEW_CASH_BOOKS_FIRST_TOOL = MONEY_TOOL_LIST_CASH_LEDGER,
    VIEW_CASH_BOOKS_LAST_TOOL = MONEY_TOOL_LIST_CASH_COUNTS
};

typedef struct view_cash_books_scratch {
    money_ledger_shared_view views[VIEW_CASH_BOOKS_PAGE_LINES];
    money_ledger_shared_count_view counts[VIEW_CASH_BOOKS_COUNTS_COMPARED];
    money_ledger_shared_totals totals;
} view_cash_books_scratch;

_Static_assert(sizeof(view_cash_books_scratch) == 6688, "the view scratch is 6,688 bytes");

extern const ev_module view_cash_books_module;

#endif
