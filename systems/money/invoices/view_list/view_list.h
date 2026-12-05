#ifndef SYSTEMS_MONEY_INVOICES_VIEW_LIST_VIEW_LIST_H
#define SYSTEMS_MONEY_INVOICES_VIEW_LIST_VIEW_LIST_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum { VIEW_LIST_SHAPE_HEAD = 1, VIEW_LIST_SHAPE_LINE = 2, VIEW_LIST_SHAPE_TEXT = 3 };

enum {
    VIEW_LIST_KEY_DATE = 1,
    VIEW_LIST_KEY_TIME = 2,
    VIEW_LIST_KEY_AMOUNT = 3,
    VIEW_LIST_KEY_COUNT = 4,
    VIEW_LIST_KEY_NAME = 5,
    VIEW_LIST_KEY_ID = 6,
    VIEW_LIST_KEY_TEXT = 7,
    VIEW_LIST_KEY_CODE = 8,
    VIEW_LIST_KEY_HASH = 9,
    VIEW_LIST_KEY_SIZE = 10
};

enum {
    VIEW_LIST_TOOL_LIST = 3,
    VIEW_LIST_TOOL_GET = 4,
    VIEW_LIST_TOOL_CORRECT = 5,
    VIEW_LIST_TOOL_LINK = 6,
    VIEW_LIST_TOOL_UNLINK = 7,
    VIEW_LIST_TOOL_MARK = 8
};

enum {
    VIEW_LIST_TEXT_BUDGET = 24000,
    VIEW_LIST_NOT_SHOWN_RESERVE = 128,
    VIEW_LIST_TOTALS_RESERVE = 4096,
    VIEW_LIST_GROUPS_CAP = 512,
    VIEW_LIST_GROUPS_SHOWN = 30,
    VIEW_LIST_CANDIDATES = 5,
    VIEW_LIST_NEARLY_FULL_PERCENT = 10,
    VIEW_LIST_CASH_DAYS_BEFORE = 2,
    VIEW_LIST_CASH_DAYS_AFTER = 7
};

typedef struct {
    uint32_t first;
    uint32_t invoices;
    uint32_t requested;
    uint32_t reserved;
    int64_t euro_cents;
} view_list_group;

typedef struct {
    view_list_group groups[VIEW_LIST_GROUPS_CAP];
} view_list_scratch;

_Static_assert(sizeof(view_list_group) == 24, "a supplier group is 24 bytes");
_Static_assert(sizeof(view_list_scratch) == 12288, "the view scratch is 12,288 bytes");
_Static_assert(VIEW_LIST_TOOL_MARK + 1 == INVOICES_TOOLS, "one reply per tool row of invoices_table");
_Static_assert(VIEW_LIST_GROUPS_SHOWN <= VIEW_LIST_GROUPS_CAP, "the shown groups are kept groups");
_Static_assert(VIEW_LIST_NOT_SHOWN_RESERVE + VIEW_LIST_TOTALS_RESERVE < VIEW_LIST_TEXT_BUDGET, "a page keeps room for lines");

extern const ev_module view_list_module;

#endif
