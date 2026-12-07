#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_ASK_INVOICES_ASK_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_ASK_INVOICES_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum { INVOICES_ASK_ARENA_BYTES = 262144, INVOICES_ASK_TEXT_BYTES = 4096 };

enum {
    INVOICES_ASK_SUBMIT_FILE = 0,
    INVOICES_ASK_LIST_FILES = 1,
    INVOICES_ASK_SUBMIT_READING = 2,
    INVOICES_ASK_LIST = 3,
    INVOICES_ASK_GET = 4,
    INVOICES_ASK_CORRECT = 5,
    INVOICES_ASK_LINK = 6,
    INVOICES_ASK_UNLINK = 7,
    INVOICES_ASK_MARK = 8,
    INVOICES_ASK_FIRST_LIST = INVOICES_ASK_LIST
};

typedef struct invoices_ask_scratch {
    _Alignas(16) unsigned char arena[INVOICES_ASK_ARENA_BYTES];
    char text[INVOICES_ASK_TEXT_BYTES];
} invoices_ask_scratch;

_Static_assert(sizeof(invoices_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(INVOICES_ASK_TEXT_BYTES <= INVOICES_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(INVOICES_ASK_MARK + 1 == INVOICES_TOOLS, "one ask per tool row of invoices_table");

extern const ev_module invoices_ask_module;

#endif
