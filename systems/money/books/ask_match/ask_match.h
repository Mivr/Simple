#ifndef SYSTEMS_MONEY_BOOKS_ASK_MATCH_ASK_MATCH_H
#define SYSTEMS_MONEY_BOOKS_ASK_MATCH_ASK_MATCH_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"

enum { ASK_MATCH_ARENA_BYTES = 262144, ASK_MATCH_TEXT_BYTES = 4096 };

enum {
    ASK_MATCH_SUGGEST = 5,
    ASK_MATCH_APPLY = 6,
    ASK_MATCH_MATCH = 7,
    ASK_MATCH_UNMATCH = 8,
    ASK_MATCH_VOID = 9,
    ASK_MATCH_FIRST_TOOL = ASK_MATCH_SUGGEST,
    ASK_MATCH_LAST_TOOL = ASK_MATCH_VOID
};

typedef struct ask_match_scratch {
    _Alignas(16) unsigned char arena[ASK_MATCH_ARENA_BYTES];
    char text[ASK_MATCH_TEXT_BYTES];
} ask_match_scratch;

_Static_assert(sizeof(ask_match_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(ASK_MATCH_TEXT_BYTES <= BOOKS_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(ASK_MATCH_LAST_TOOL < BOOKS_FAMILY_TOOLS, "the match tools are rows of the books family");

extern const ev_module ask_match_module;

#endif
