#ifndef SYSTEMS_MONEY_BOOKS_ASK_MATCH_SRC_ASK_MATCH_GLUE_H
#define SYSTEMS_MONEY_BOOKS_ASK_MATCH_SRC_ASK_MATCH_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_match/ask_match.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    ASK_MATCH_FIXED_MATCH = 216,
    ASK_MATCH_FIXED_UNMATCH = 40,
    ASK_MATCH_FIXED_ANSWERED = 120,
    ASK_MATCH_ID_LISTS = 4,
    ASK_MATCH_AMOUNT_KEYS = 5
};

_Static_assert(sizeof(books_match) == ASK_MATCH_FIXED_MATCH, "the fixed part of match");
_Static_assert(sizeof(books_unmatch) == ASK_MATCH_FIXED_UNMATCH, "the fixed part of unmatch");
_Static_assert(sizeof(books_answered) == ASK_MATCH_FIXED_ANSWERED, "the fixed part of answered_match");

typedef struct ask_match_inputs {
    const bankbook_book *book;
    const recon_matches *matches;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
} ask_match_inputs;

typedef struct ask_match_run {
    const call_request *call;
    args_reader *reader;
    const ask_match_inputs *reads;
    int32_t today;
    uint32_t reserved;
    ev_out *out;
} ask_match_run;

typedef struct ask_match_plan {
    books_match request;
    books_match_member members[BOOKS_MATCH_MEMBERS_MAX];
    argpick_ids ids[ASK_MATCH_ID_LISTS];
    argpick_map amounts;
    uint32_t count;
    bool full;
    uint8_t reserved[3];
} ask_match_plan;

bool ask_match_emit_books_suggest(ev_out *out, const books_suggest *event);
bool ask_match_emit_books_apply_suggestions(ev_out *out, const books_apply_suggestions *event);
unsigned char *ask_match_emit_books_match(ev_out *out, const books_match *event, uint32_t tail_bytes);
unsigned char *ask_match_emit_books_unmatch(ev_out *out, const books_unmatch *event, uint32_t tail_bytes);
bool ask_match_emit_books_void(ev_out *out, const books_void *event);
unsigned char *ask_match_emit_books_answered_match(ev_out *out, const books_answered *event, uint32_t tail_bytes);
const bankbook_book *ask_match_read_book(const ev_view *view);
const recon_matches *ask_match_read_matches(const ev_view *view);
const money_ledger_shared_ledger *ask_match_read_ledger(const ev_view *view);
const money_invoices_slice *ask_match_read_invoices(const ev_view *view);
const money_bank_bank *ask_match_read_bank(const ev_view *view);
const money_venue_venue *ask_match_read_venue(const ev_view *view);

void ask_match_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_match_suggest(const ask_match_run *run);
void ask_match_apply(const ask_match_run *run);
void ask_match_match(const ask_match_run *run);
void ask_match_unmatch(const ask_match_run *run);
void ask_match_void(const ask_match_run *run);

bool ask_match_settled(const ask_match_run *run);
void ask_match_commit(ev_out *out, unsigned char *tail, const void *bytes, uint32_t length);
bool ask_match_keys(const ask_match_run *run, const char *const *names, uint8_t count);
void ask_match_fail_number(const ask_match_run *run, const char *before, uint64_t number, const char *after);
void ask_match_account(const ask_match_run *run, uint8_t *account);

void ask_match_formats(const ask_match_run *run, ask_match_plan *plan);
void ask_match_why(const ask_match_run *run, ask_match_plan *plan);
void ask_match_why_rules(const ask_match_run *run, const ask_match_plan *plan);
void ask_match_exist(const ask_match_run *run, const ask_match_plan *plan);
void ask_match_build(const ask_match_run *run, ask_match_plan *plan);
void ask_match_amounts_named(const ask_match_run *run, ask_match_plan *plan);

#endif
