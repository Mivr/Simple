#ifndef SYSTEMS_MONEY_BOOKS_VIEW_MATCH_VIEW_MATCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_MATCH_VIEW_MATCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/books/rules/rules.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { VIEW_MATCH_SHAPE_HEAD = 1, VIEW_MATCH_SHAPE_LINE = 2, VIEW_MATCH_SHAPE_TEXT = 3 };

enum {
    VIEW_MATCH_KEY_TEXT = 1,
    VIEW_MATCH_KEY_DATE = 2,
    VIEW_MATCH_KEY_AMOUNT = 3,
    VIEW_MATCH_KEY_NUMBER = 4,
    VIEW_MATCH_KEY_LABEL = 5,
    VIEW_MATCH_KEY_NAME = 6,
    VIEW_MATCH_KEY_REFERENCE = 7,
    VIEW_MATCH_KEY_PARTY_ACCOUNT = 8,
    VIEW_MATCH_KEY_OFFSET = 10,
    VIEW_MATCH_KEY_COUNTERPARTY = 11,
    VIEW_MATCH_KEY_SUPPLIER = 12,
    VIEW_MATCH_KEY_INVOICE_NUMBER = 13,
    VIEW_MATCH_KEY_PERSON = 14
};

enum {
    VIEW_MATCH_TOOL_SUGGEST = 5,
    VIEW_MATCH_TOOL_APPLY = 6,
    VIEW_MATCH_TOOL_MATCH = 7,
    VIEW_MATCH_TOOL_UNMATCH = 8,
    VIEW_MATCH_TOOL_VOID = 9,
    VIEW_MATCH_FIRST_TOOL = VIEW_MATCH_TOOL_SUGGEST,
    VIEW_MATCH_LAST_TOOL = VIEW_MATCH_TOOL_VOID
};

enum {
    VIEW_MATCH_TEXT_BUDGET = 24000,
    VIEW_MATCH_NOT_SHOWN_RESERVE = 128,
    VIEW_MATCH_RANGE_DAYS = 62,
    VIEW_MATCH_LAST_DAY = 84005,
    VIEW_MATCH_CURRENCY_EUR = 978,
    VIEW_MATCH_EACH_MEMBERS = 2,
    VIEW_MATCH_VOID_REASONS = 3
};

typedef struct view_match_pick {
    rules_item item;
    rules_plan plan;
    planner_outcome outcome;
} view_match_pick;

typedef struct view_match_scratch {
    view_match_pick pick;
    rules_plan plan;
    uint32_t matches[RECON_SUBJECT_MATCHES_MAX];
    uint32_t reserved;
} view_match_scratch;

_Static_assert(VIEW_MATCH_LAST_TOOL < BOOKS_FAMILY_TOOLS, "the match group is in the books family");
_Static_assert(PLANNER_EACH_MAX == RECON_MATCH_MEMBERS_MAX, "a match holds at most 32 members");

extern const ev_module view_match_module;

#endif
