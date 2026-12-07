#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_ASK_COUNTS_ASK_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_ASK_COUNTS_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { COUNTS_TOOL_ADD = 0, COUNTS_TOOL_SHOW = 1, COUNTS_TOOL_COUNT = 2 };

enum { COUNTS_ASK_TOOLS = 2 };

enum { COUNTS_ASK_ARENA_BYTES = 262144, COUNTS_ASK_TEXT_BYTES = 4096 };

typedef struct counts_ask_scratch {
    _Alignas(16) unsigned char arena[COUNTS_ASK_ARENA_BYTES];
    char text[COUNTS_ASK_TEXT_BYTES];
} counts_ask_scratch;

_Static_assert(sizeof(counts_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(COUNTS_ASK_TEXT_BYTES <= COUNTS_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");

extern const ev_module counts_ask_module;
extern const declare_tool counts_ask_rows[];
extern const declare_table counts_ask_table;

#endif
