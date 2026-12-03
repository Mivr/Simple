#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_VIEW_MONEY_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_VIEW_MONEY_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { VIEW_MONEY_SHAPE_HEAD = 1, VIEW_MONEY_SHAPE_LINE = 2, VIEW_MONEY_SHAPE_TEXT = 3 };

enum {
    VIEW_MONEY_KEY_DATE = 1,
    VIEW_MONEY_KEY_WEEKDAY = 2,
    VIEW_MONEY_KEY_TIME = 3,
    VIEW_MONEY_KEY_AMOUNT = 4,
    VIEW_MONEY_KEY_PERCENT = 5,
    VIEW_MONEY_KEY_COUNT = 6,
    VIEW_MONEY_KEY_NAME = 7,
    VIEW_MONEY_KEY_ID = 8,
    VIEW_MONEY_KEY_TEXT = 9
};

enum { VIEW_MONEY_TOOL_GET = 0, VIEW_MONEY_TOOL_LIST = 1, VIEW_MONEY_TOOL_SET = 2 };

enum {
    VIEW_MONEY_TEXT_BUDGET = 24000,
    VIEW_MONEY_NOT_SHOWN_RESERVE = 128,
    VIEW_MONEY_EVENTS_PER_NIGHT = 8,
    VIEW_MONEY_NAMES_PER_LINE = 4,
    VIEW_MONEY_NIGHTS_MAX = 62
};

_Static_assert(VIEW_MONEY_TOOL_SET + 1 == MONEY_TOOLS_OF_MONEY, "one reply per tool row of the money toolset");
_Static_assert(VIEW_MONEY_NIGHTS_MAX == MONEY_LIST_OFFSET_MAX, "an offset skips at most the nights of a range");
_Static_assert(VIEW_MONEY_NAMES_PER_LINE <= VIEW_MONEY_EVENTS_PER_NIGHT, "every named event was fetched");

extern const ev_module view_money_module;

#endif
