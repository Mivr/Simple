#ifndef SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_MODEL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/books/rules/rules.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { MODEL_TEXT_BYTES = 262144, MODEL_BUDGET = 24000, MODEL_RESERVE = 128, MODEL_EACH = 2 };

typedef struct model_state {
    const bankbook_book *book;
    const recon_matches *matches;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    bool complete;
    uint8_t reserved[7];
} model_state;

typedef struct model_reply {
    bool silent;
    bool is_error;
    uint8_t reserved[6];
    core_str_t text;
} model_reply;

typedef struct model_call {
    const books_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} model_call;

typedef struct model_failure {
    uint8_t kind;
    uint8_t reject;
    uint8_t member_kind;
    uint8_t plan_reason;
    uint32_t member_ref;
    uint32_t match;
    uint32_t members;
    uint32_t held;
    int32_t day;
    int32_t match_day;
    int64_t money;
    int64_t explained;
    int64_t open;
} model_failure;

typedef struct model_why {
    uint8_t reason;
    uint8_t undocumented;
    int32_t night;
    uint32_t payee;
} model_why;

model_reply match_model_answered(const model_state *state, const model_call *call);

void match_model_reset(void);
void match_model_put(const char *literal);
void model_put_bytes(const void *bytes, size_t length);
void match_model_u64(uint64_t value);
void match_model_cents(int64_t cents);
void match_model_date(int64_t day);
void match_model_month(int64_t day);
void match_model_money(int64_t cents, uint16_t currency);
void model_eur(int64_t cents);
void match_model_count(uint64_t count, const char *one, const char *many);
size_t match_model_length(void);
void match_model_truncate(size_t length);
const char *match_model_chars(void);
int64_t match_model_add(int64_t first, int64_t second);
int64_t match_model_subtract(int64_t first, int64_t second);
int64_t model_magnitude(int64_t value);
void model_label(const bankbook_book *book, uint32_t account);
uint16_t match_model_currency(const bankbook_book *book, uint32_t account);
void model_of_label(const bankbook_book *book, uint32_t account);

void model_item(uint8_t kind, uint32_t ref);
void model_money_line(const model_state *state, uint8_t kind, uint32_t ref);
void model_signed(const model_state *state, uint8_t kind, uint32_t ref);
void model_documents(const model_state *state, const recon_member *const *members, size_t count);
void model_invoice_line_of(const model_state *state, uint32_t invoice);
void model_request_line_of(const model_state *state, uint32_t request);
void model_why_words(const model_state *state, const model_why *why);
void model_reason_line(const model_state *state, const recon_member *member);
void model_note(const rules_plan *plan, uint32_t member, uint8_t note, uint32_t match);
void model_warning(const rules_plan *plan, uint32_t member, uint8_t note, uint8_t code);
void model_removed(const rules_plan *plan, uint32_t member, uint8_t note, uint32_t match);
void model_removal_warning(const rules_plan *plan, uint32_t member, uint8_t note, uint8_t code);
void model_plan_of(rules_plan *plan, const recon_member *const *members, size_t count);
size_t model_members(const model_state *state, uint32_t match, const recon_member **members);

void match_model_refusal(const model_failure *failure);
void model_failure_words(const model_failure *failure);
void model_failure_of(const model_state *state, const books_answered *answered, model_failure *failure);
void match_model_apply(const model_state *state, const model_call *call);
void model_apply_closed(const books_answered *answered);
void model_matched(const model_state *state, const model_call *call);
void model_each(const model_state *state, const books_answered *answered);
void model_listed(const model_state *state, const books_match_member *member, const model_why *why);
void model_match_items(const model_state *state, uint32_t match);
void model_match_refused(const model_state *state, const books_answered *answered);
void model_dissolved(const model_state *state, const model_call *call);
void model_unmatch_refused(const model_state *state, const books_answered *answered);
void model_voided(const model_state *state, const books_answered *answered);
void model_void_refused(const books_answered *answered);
void model_suggest(const model_state *state, const books_answered *answered);

#endif
