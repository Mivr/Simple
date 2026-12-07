#ifndef SYSTEMS_MONEY_BOOKS_ASK_LINES_ASK_LINES_H
#define SYSTEMS_MONEY_BOOKS_ASK_LINES_ASK_LINES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"

enum { ASK_LINES_ARENA_BYTES = 262144, ASK_LINES_TEXT_BYTES = 4096 };

enum {
    ASK_LINES_TOOL_ACCOUNTS = 0,
    ASK_LINES_TOOL_SET_ACCOUNT = 1,
    ASK_LINES_TOOL_SUBMIT_STATEMENT = 2,
    ASK_LINES_TOOL_SUBMIT_LINES = 3,
    ASK_LINES_TOOL_LINES = 4,
    ASK_LINES_TOOLS = 5
};

enum { ASK_LINES_REFUSAL_LABEL_TAKEN = 1 };

enum {
    ASK_LINES_RANGE_DAYS = 62,
    ASK_LINES_STATEMENT_DAYS = 400,
    ASK_LINES_NEAR_DAYS = 7,
    ASK_LINES_SHORT_MAX = 65535,
    ASK_LINES_UTC_OFFSET_S = 7200,
    ASK_LINES_MICROSECONDS = 1000000
};

static const int64_t ASK_LINES_BALANCE_MAX_CENTS = 10000000000;

typedef struct ask_lines_scratch {
    _Alignas(16) unsigned char arena[ASK_LINES_ARENA_BYTES];
    books_line_put lines[BOOKS_SUBMIT_LINES_MAX];
    char text[ASK_LINES_TEXT_BYTES];
} ask_lines_scratch;

_Static_assert(sizeof(ask_lines_scratch) == 285040, "the ask scratch is 285,040 bytes");
_Static_assert(ASK_LINES_TEXT_BYTES <= BOOKS_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(ASK_LINES_TOOL_LINES + 1 == ASK_LINES_TOOLS, "one ask per tool of the lines group");
_Static_assert(ASK_LINES_TOOLS < BOOKS_FAMILY_TOOLS, "the lines group is the head of the books family");
_Static_assert(BOOKS_ACCOUNTS_MAX == 16, "an account id is 1 to 16");
_Static_assert(BOOKS_STATEMENTS_MAX == 1024, "the statement_id text says 1024");
_Static_assert(BOOKS_FILES_MAX == 8192, "the file texts say 8192");
_Static_assert(BOOKS_LINE_COUNT_MAX == 8192, "the line_count text says 8192");
_Static_assert(BOOKS_OFFSET_MAX == 16384, "the offset text says 16384");
_Static_assert(BOOKS_SUBMIT_LINES_MAX == 50, "the lines text says 50");
_Static_assert(BOOKS_AMOUNT_MAX_CENTS == 100000000, "the amount text says 1000000");
_Static_assert(BOOKS_NAME_MAX == 140 && BOOKS_REFERENCE_MAX == 140, "line texts are cut to 140 bytes");
_Static_assert(BOOKS_PARTY_ACCOUNT_MAX == 34 && BOOKS_IBAN_MAX == 34, "the code texts say 34");

extern const ev_module ask_lines_module;

#endif
