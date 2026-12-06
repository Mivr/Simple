#ifndef SYSTEMS_MONEY_BOOKS_VIEW_LINES_VIEW_LINES_H
#define SYSTEMS_MONEY_BOOKS_VIEW_LINES_VIEW_LINES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum { VIEW_LINES_SHAPE_HEAD = 1, VIEW_LINES_SHAPE_LINE = 2, VIEW_LINES_SHAPE_TEXT = 3 };

enum {
    VIEW_LINES_KEY_TEXT = 1,
    VIEW_LINES_KEY_DATE = 2,
    VIEW_LINES_KEY_AMOUNT = 3,
    VIEW_LINES_KEY_NUMBER = 4,
    VIEW_LINES_KEY_LABEL = 5,
    VIEW_LINES_KEY_NAME = 6,
    VIEW_LINES_KEY_REFERENCE = 7,
    VIEW_LINES_KEY_PARTY_ACCOUNT = 8,
    VIEW_LINES_KEY_IBAN = 9,
    VIEW_LINES_KEY_OFFSET = 10,
    VIEW_LINES_KEY_COUNTERPARTY = 11
};

enum {
    VIEW_LINES_TOOL_ACCOUNTS = 0,
    VIEW_LINES_TOOL_SET_ACCOUNT = 1,
    VIEW_LINES_TOOL_SUBMIT_STATEMENT = 2,
    VIEW_LINES_TOOL_SUBMIT_LINES = 3,
    VIEW_LINES_TOOL_LINES = 4,
    VIEW_LINES_TOOLS = 5
};

enum {
    VIEW_LINES_TEXT_BUDGET = 24000,
    VIEW_LINES_NOT_SHOWN_RESERVE = 128,
    VIEW_LINES_RANGE_DAYS = 62,
    VIEW_LINES_MONTHS_SHOWN = 3,
    VIEW_LINES_NEARLY_FULL_PERCENT = 90,
    VIEW_LINES_LAST_DAY = 84005,
    VIEW_LINES_CURRENCY_EUR = 978,
    VIEW_LINES_REFUSAL_LABEL_TAKEN = 1,
    VIEW_LINES_MEMBERS_WALKED = 32
};

typedef struct view_lines_scratch {
    uint32_t order[BOOKS_LINES_MAX];
    uint32_t matches[RECON_SUBJECT_MATCHES_MAX];
    uint32_t reserved;
} view_lines_scratch;

_Static_assert(sizeof(view_lines_scratch) == 66560, "the view scratch is 66,560 bytes");
_Static_assert(VIEW_LINES_TOOLS == 5, "the lines group has five tools");
_Static_assert(VIEW_LINES_TOOLS < BOOKS_FAMILY_TOOLS, "the lines group is the head of the books family");
_Static_assert(RECON_MATCH_MEMBERS_MAX == VIEW_LINES_MEMBERS_WALKED, "a match walks all its members");

extern const ev_module view_lines_module;

#endif
