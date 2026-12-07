#ifndef SYSTEMS_MONEY_MONEY_ASK_CASH_ASK_CASH_H
#define SYSTEMS_MONEY_MONEY_ASK_CASH_ASK_CASH_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { ASK_CASH_ARENA_BYTES = 262144, ASK_CASH_TEXT_BYTES = 4096 };

enum {
    ASK_CASH_FIRST_TOOL = MONEY_TOOL_LIST_CASH_LEDGER,
    ASK_CASH_FIRST_WRITE = MONEY_TOOL_ADD_CASH_ENTRY,
    ASK_CASH_TOOLS = MONEY_TOOLS - MONEY_TOOLS_OF_MONEY
};

enum {
    ASK_CASH_RANGE_NIGHTS = 366,
    ASK_CASH_LIST_SPAN = 6,
    ASK_CASH_COUNTS_SPAN = 365,
    ASK_CASH_SUMMARY_OFFSET_MAX = 366,
    ASK_CASH_COUNTS_OFFSET_MAX = 512,
    ASK_CASH_UTC_OFFSET_S = 7200,
    ASK_CASH_MICROSECONDS = 1000000
};

typedef struct ask_cash_scratch {
    _Alignas(16) unsigned char arena[ASK_CASH_ARENA_BYTES];
    char text[ASK_CASH_TEXT_BYTES];
} ask_cash_scratch;

_Static_assert(sizeof(ask_cash_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(ASK_CASH_TEXT_BYTES <= MONEY_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(ASK_CASH_FIRST_TOOL == MONEY_TOOLS_OF_MONEY, "the cash tools follow the money tools");
_Static_assert(ASK_CASH_TOOLS == 8, "eight cash tools");

extern const ev_module ask_cash_module;

#endif
