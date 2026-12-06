#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_ASK_MONEY_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_ASK_MONEY_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { ASK_MONEY_ARENA_BYTES = 262144, ASK_MONEY_TEXT_BYTES = 4096 };

enum { ASK_MONEY_HAS_LOW = 1, ASK_MONEY_HAS_HIGH = 2, ASK_MONEY_HAS_BAR = 4, ASK_MONEY_HAS_DOOR = 8 };

enum { ASK_MONEY_NIGHTS_MAX = 62, ASK_MONEY_EURO_MAX = 1000000, ASK_MONEY_CENTS_MAX = 100000000 };

typedef struct ask_money_scratch {
    _Alignas(16) unsigned char arena[ASK_MONEY_ARENA_BYTES];
    char text[ASK_MONEY_TEXT_BYTES];
} ask_money_scratch;

_Static_assert(sizeof(ask_money_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(ASK_MONEY_TEXT_BYTES <= MONEY_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert((ASK_MONEY_HAS_LOW | ASK_MONEY_HAS_HIGH | ASK_MONEY_HAS_BAR | ASK_MONEY_HAS_DOOR) ==
                   MONEY_FORECAST_HAS_ALL,
               "the four parts are the catalog's has bits");
_Static_assert(ASK_MONEY_NIGHTS_MAX == MONEY_LIST_OFFSET_MAX, "an offset skips at most the nights of a range");
_Static_assert((int64_t)ASK_MONEY_EURO_MAX * 100 == ASK_MONEY_CENTS_MAX, "the euro limit is the cents limit");
_Static_assert(ASK_MONEY_CENTS_MAX == MONEY_FORECAST_MAX_CENTS, "the tool limit is the forecast limit");
_Static_assert(MONEY_TOOL_SET_NIGHT_FORECAST + 1 == MONEY_TOOLS_OF_MONEY, "one ask per tool row of the money toolset");

extern const ev_module ask_money_module;

#endif
