#ifndef SYSTEMS_MONEY_BOOKS_VIEW_STATUS_VIEW_STATUS_H
#define SYSTEMS_MONEY_BOOKS_VIEW_STATUS_VIEW_STATUS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/monthcheck/monthcheck.h"

enum { VIEW_STATUS_SHAPE_TEXT = 1, VIEW_STATUS_SHAPE_LINE = 2 };

enum {
    VIEW_STATUS_KEY_TEXT = 1,
    VIEW_STATUS_KEY_DATE = 2,
    VIEW_STATUS_KEY_AMOUNT = 3,
    VIEW_STATUS_KEY_NUMBER = 4,
    VIEW_STATUS_KEY_LABEL = 5,
    VIEW_STATUS_KEY_NAME = 6,
    VIEW_STATUS_KEY_NOTE = 7
};

enum {
    VIEW_STATUS_TOOL_STATUS = 10,
    VIEW_STATUS_TOOL_CONFIRM = 11,
    VIEW_STATUS_TOOL_CLOSE = 19,
    VIEW_STATUS_TOOL_REOPEN = 20
};

enum {
    VIEW_STATUS_ITEMS = 9,
    VIEW_STATUS_ITEMS_COMPUTED = 8,
    VIEW_STATUS_LAST_DAY = 84005,
    VIEW_STATUS_UTC_OFFSET_S = 7200,
    VIEW_STATUS_MICROSECONDS = 1000000,
    VIEW_STATUS_CURRENCY_EUR = 978,
    VIEW_STATUS_NOTE_MAX = 56
};

typedef struct view_status_scratch {
    monthcheck_list list;
    books_month_figures figures;
} view_status_scratch;

_Static_assert(sizeof(view_status_scratch) == 360, "the view scratch is 360 bytes");
_Static_assert(VIEW_STATUS_TOOL_STATUS == BOOKS_FAMILY_TOOLS, "the month-end tools follow the books family");
_Static_assert(VIEW_STATUS_TOOL_REOPEN + 1 == BOOKS_TOOLS, "reopen_month ends the table");
_Static_assert(VIEW_STATUS_ITEMS == BOOKS_ITEM_PACKAGE_SENT, "nine checklist items");

extern const ev_module view_status_module;

#endif
