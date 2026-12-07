#ifndef SYSTEMS_MONEY_BOOKS_ASK_CLOSE_ASK_CLOSE_H
#define SYSTEMS_MONEY_BOOKS_ASK_CLOSE_ASK_CLOSE_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"

enum { ASK_CLOSE_ARENA_BYTES = 262144, ASK_CLOSE_TEXT_BYTES = 4096 };

enum {
    ASK_CLOSE_STATUS = 10,
    ASK_CLOSE_CONFIRM = 11,
    ASK_CLOSE_DEVICES = 12,
    ASK_CLOSE_SET_DEVICE = 13,
    ASK_CLOSE_REPORT = 14,
    ASK_CLOSE_FISCAL = 15,
    ASK_CLOSE_CLASS = 16,
    ASK_CLOSE_PNL = 17,
    ASK_CLOSE_EXPORT = 18,
    ASK_CLOSE_CLOSE = 19,
    ASK_CLOSE_REOPEN = 20,
    ASK_CLOSE_FIRST_TOOL = ASK_CLOSE_STATUS,
    ASK_CLOSE_LAST_TOOL = ASK_CLOSE_REOPEN
};

enum {
    ASK_CLOSE_REFUSAL_LABEL_TAKEN = 1,
    ASK_CLOSE_REFUSAL_SERIAL_TAKEN = 2,
    ASK_CLOSE_REFUSAL_PRINTED_ONLY = 3
};

enum { ASK_CLOSE_OFFSET_MAX = 65535, ASK_CLOSE_EURO = 978, ASK_CLOSE_LEV = 975 };

typedef struct ask_close_scratch {
    _Alignas(16) unsigned char arena[ASK_CLOSE_ARENA_BYTES];
    char text[ASK_CLOSE_TEXT_BYTES];
} ask_close_scratch;

_Static_assert(sizeof(ask_close_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(ASK_CLOSE_TEXT_BYTES <= BOOKS_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(ASK_CLOSE_FIRST_TOOL == BOOKS_FAMILY_TOOLS, "the month-end tools follow the books family");
_Static_assert(ASK_CLOSE_LAST_TOOL + 1 == BOOKS_TOOLS, "the month-end tools end the table");
_Static_assert(ASK_CLOSE_LAST_TOOL - ASK_CLOSE_FIRST_TOOL + 1 == BOOKS_MONTHEND_TOOLS, "eleven month-end tools");
_Static_assert(ASK_CLOSE_OFFSET_MAX <= UINT16_MAX, "the export offset fits the answer");

extern const ev_module ask_close_module;

#endif
