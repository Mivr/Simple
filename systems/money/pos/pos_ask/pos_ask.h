#ifndef SYSTEMS_MONEY_POS_POS_ASK_POS_ASK_H
#define SYSTEMS_MONEY_POS_POS_ASK_POS_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum { POS_ASK_ARENA_BYTES = 262144, POS_ASK_TEXT_BYTES = 4096 };

typedef struct pos_ask_scratch {
    _Alignas(16) unsigned char arena[POS_ASK_ARENA_BYTES];
    char text[POS_ASK_TEXT_BYTES];
} pos_ask_scratch;

_Static_assert(sizeof(pos_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(POS_ASK_TEXT_BYTES <= POS_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(POS_TOOL_REMOVE_CATEGORY + 1 == POS_TOOLS, "one ask per tool row of pos_table");

extern const ev_module pos_ask_module;

#endif
