#ifndef SYSTEMS_MONEY_BOOKS_RULES_RULES_H
#define SYSTEMS_MONEY_BOOKS_RULES_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    RULES_CANDIDATES_MAX = 4,
    RULES_REFS_MAX = 4,
    RULES_MONEY_IDS_MAX = 2,
    RULES_PLAN_MAX = RECON_MATCH_MEMBERS_MAX,
    RULES_LINKED_MAX = RECON_MATCH_MEMBERS_MAX - 1,
    RULES_IBAN_INVOICES_MAX = 16,
    RULES_NEAR_DAYS = 3,
    RULES_REQUEST_DAYS = 30,
    RULES_FEE_ROW_CENTS = 500,
    RULES_NUMBER_DIGITS_MAX = 48
};

enum {
    RULES_OWN_TRANSFER = 1,
    RULES_CASH_MOVEMENT = 2,
    RULES_FEE_ROW = 3,
    RULES_CARD_SETTLEMENT = 4,
    RULES_REQUEST_BY_IBAN = 5,
    RULES_INVOICE_BY_IBAN = 6,
    RULES_INVOICE_BY_NUMBER = 7,
    RULES_LINKED_INVOICES = 8,
    RULES_CASH_ONLY = 9,
    RULES_COUNT = 9
};

typedef struct rules_inputs {
    const bankbook_book *book;
    const recon_matches *matches;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const recon_draft *draft;
} rules_inputs;

typedef struct rules_range {
    int32_t from_day;
    int32_t to_day;
    uint8_t account;
    uint8_t source;
    uint8_t reserved[2];
} rules_range;

typedef struct rules_cursor {
    uint32_t last;
    uint32_t reserved;
} rules_cursor;

typedef struct rules_candidate {
    int32_t night;
    uint32_t refs[RULES_REFS_MAX];
    uint8_t rule;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t certain;
    uint8_t transit;
    uint8_t ref_count;
    uint8_t reserved;
} rules_candidate;

typedef struct rules_item {
    uint32_t item;
    uint8_t source;
    uint8_t count;
    uint8_t reserved[2];
    rules_candidate candidates[RULES_CANDIDATES_MAX];
} rules_item;

typedef struct rules_tally {
    uint32_t items;
    uint32_t certain;
} rules_tally;

typedef struct rules_plan {
    books_match_member members[RULES_PLAN_MAX];
    uint32_t count;
    int32_t night;
    uint32_t payee;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t reserved[2];
} rules_plan;

_Static_assert(sizeof(rules_candidate) == 28, "a candidate is 28 bytes");
_Static_assert(sizeof(rules_item) == 120, "an item with its candidates is 120 bytes");
_Static_assert(sizeof(rules_plan) == 528, "a plan is 528 bytes");
_Static_assert(RULES_PLAN_MAX == BOOKS_MATCH_MEMBERS_MAX, "a plan holds the members of one match");

extern const ev_module rules_module;

void rules_cursor_start(rules_cursor *cursor);
bool rules_next_item(const rules_inputs *reads, const rules_range *range, rules_cursor *cursor, rules_item *item);
bool rules_find(const rules_inputs *reads, rules_item *item);
bool rules_item_certain(const rules_item *item);
bool rules_tally_of(const rules_inputs *reads, const rules_range *range, rules_tally *tally);
const rules_candidate *rules_to_apply(const rules_item *item);

bool rules_plan_of(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                   rules_plan *plan);
size_t rules_line_ids(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                      uint32_t ids[RULES_MONEY_IDS_MAX]);
size_t rules_cash_ids(const rules_item *item, const rules_candidate *candidate, uint32_t ids[RULES_MONEY_IDS_MAX]);
size_t rules_invoices_of(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                         uint32_t out[RULES_LINKED_MAX]);
core_str_t rules_words(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate);

bool rules_is_money(uint8_t kind);
int64_t rules_line_euro(const rules_inputs *reads, uint32_t line);
int64_t rules_cash_signed(const rules_inputs *reads, uint32_t entry);
int64_t rules_open(const rules_inputs *reads, uint8_t kind, uint32_t ref);
int32_t rules_money_day(const rules_inputs *reads, uint8_t kind, uint32_t ref);
bool rules_voided(const rules_inputs *reads, uint8_t kind, uint32_t ref);
bool rules_settled(const rules_inputs *reads, uint8_t kind, uint32_t ref);
recon_line rules_line_facts(const rules_inputs *reads, uint32_t line);
uint32_t rules_first_match_of(const rules_inputs *reads, uint8_t kind, uint32_t ref);
int64_t rules_reason_sign(uint8_t reason);

void rules_plan_clear(rules_plan *plan);
bool rules_plan_add(rules_plan *plan, uint8_t kind, uint32_t ref);
bool rules_given(const rules_plan *plan, uint32_t member, int64_t *cents);
bool rules_allocation(const rules_inputs *reads, const rules_plan *plan, uint32_t member, int64_t *cents);
bool rules_money_sum(const rules_inputs *reads, const rules_plan *plan, int64_t *sum);
bool rules_explained_sum(const rules_inputs *reads, const rules_plan *plan, int64_t *sum);

#endif
