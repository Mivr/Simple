#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/money/books/ask_match/src/ask_match_glue.h"

enum { ASK_MATCH_KEY_REASON = 4 };

static const char ask_match_amounts_text[] =
    "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
    "invoice:<id>, request:<id> or reason.";

static const args_field ask_match_id_fields[ASK_MATCH_ID_LISTS] = {
    {.name = "line_ids", .wrong = "line_ids: give at most 16 different ids.", .low = 1, .high = BOOKS_LINES_MAX},
    {.name = "cash_ids", .wrong = "cash_ids: give at most 16 different ids.", .low = 1,
     .high = LEDGER_SHARED_ENTRIES_CAP},
    {.name = "invoice_ids", .wrong = "invoice_ids: give at most 16 different ids.", .low = 1,
     .high = MONEY_INVOICES_CAP},
    {.name = "request_ids", .wrong = "request_ids: give at most 4 different ids.", .low = 1,
     .high = MONEY_BANK_REQUESTS_CAP},
};

static const uint32_t ask_match_id_most[ASK_MATCH_ID_LISTS] = {16, 16, 16, 4};

static const char *const ask_match_missing_words[ASK_MATCH_ID_LISTS] = {
    "line_ids: no line ", "cash_ids: no cash entry ", "invoice_ids: no invoice ", "request_ids: no request "};

static const uint8_t ask_match_kinds[ASK_MATCH_ID_LISTS] = {BOOKS_MEMBER_LINE, BOOKS_MEMBER_CASH,
                                                            BOOKS_MEMBER_INVOICE, BOOKS_MEMBER_REQUEST};

static const char *const ask_match_amount_words[ASK_MATCH_AMOUNT_KEYS] = {"line:", "cash:", "invoice:", "request:",
                                                                          "reason"};

static const args_keys ask_match_amount_keys = {.names = ask_match_amount_words, .count = ASK_MATCH_AMOUNT_KEYS};

static const args_field ask_match_amounts_field = {.name = "amounts", .wrong = ask_match_amounts_text, .low = 1,
                                                   .high = BOOKS_AMOUNT_MAX_CENTS};

void ask_match_formats(const ask_match_run *run, ask_match_plan *plan) {
    for (uint32_t list = 0; list < ASK_MATCH_ID_LISTS; list++) {
        plan->ids[list].most = ask_match_id_most[list];
        (void)argpick_distinct_ids(run->reader, &ask_match_id_fields[list], &plan->ids[list]);
    }
    plan->amounts.keys = &ask_match_amount_keys;
    (void)argpick_amounts(run->reader, &ask_match_amounts_field, &plan->amounts);
    ask_match_why(run, plan);
}

static bool ask_match_held(const ask_match_inputs *reads, uint8_t kind, uint32_t ref) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return bankbook_line_of(reads->book, ref) != NULL;
    case BOOKS_MEMBER_CASH: return money_ledger_shared_entry(reads->ledger, ref) != NULL;
    case BOOKS_MEMBER_INVOICE: return money_invoices_exists(reads->invoices, ref);
    default: return money_bank_request_of(reads->bank, ref) != NULL;
    }
}

void ask_match_exist(const ask_match_run *run, const ask_match_plan *plan) {
    for (uint32_t list = 0; list < ASK_MATCH_ID_LISTS; list++) {
        for (uint32_t index = 0; index < plan->ids[list].used; index++) {
            uint32_t ref = plan->ids[list].ids[index];
            if (args_failing(run->reader)) return;
            if (ask_match_held(run->reads, ask_match_kinds[list], ref)) continue;
            ask_match_fail_number(run, ask_match_missing_words[list], ref, ".");
        }
    }
}

static books_match_member *ask_match_member(ask_match_plan *plan, uint8_t kind, uint32_t ref) {
    uint32_t used = plan->count < BOOKS_MATCH_MEMBERS_MAX ? plan->count : BOOKS_MATCH_MEMBERS_MAX;
    for (uint32_t index = 0; index < used; index++) {
        if (plan->members[index].kind == kind && plan->members[index].ref == ref) return &plan->members[index];
    }
    return NULL;
}

static void ask_match_add(ask_match_plan *plan, uint8_t kind, uint32_t ref) {
    books_match_member *member;
    if (plan->count >= BOOKS_MATCH_MEMBERS_MAX) {
        plan->full = true;
        return;
    }
    member = &plan->members[plan->count++];
    memset(member, 0, sizeof *member);
    member->kind = kind;
    member->ref = ref;
}

static void ask_match_add_list(ask_match_plan *plan, uint32_t list) {
    for (uint32_t index = 0; index < plan->ids[list].used; index++) {
        ask_match_add(plan, ask_match_kinds[list], plan->ids[list].ids[index]);
    }
}

static void ask_match_add_request_invoices(const ask_match_run *run, ask_match_plan *plan) {
    uint32_t found[BOOKS_MATCH_MEMBERS_MAX - 1];
    const argpick_ids *requests = &plan->ids[ASK_MATCH_ID_LISTS - 1];
    for (uint32_t index = 0; index < requests->used; index++) {
        size_t count = money_invoices_of_request(run->reads->invoices, requests->ids[index], found,
                                                 BOOKS_MATCH_MEMBERS_MAX - 1);
        if (count > BOOKS_MATCH_MEMBERS_MAX - 1) plan->full = true;
        for (size_t invoice = 0; invoice < count && invoice < BOOKS_MATCH_MEMBERS_MAX - 1; invoice++) {
            if (ask_match_member(plan, BOOKS_MEMBER_INVOICE, found[invoice]) != NULL) continue;
            ask_match_add(plan, BOOKS_MEMBER_INVOICE, found[invoice]);
        }
    }
}

void ask_match_build(const ask_match_run *run, ask_match_plan *plan) {
    if (args_failing(run->reader)) return;
    ask_match_add_list(plan, 0);
    ask_match_add_list(plan, 1);
    ask_match_add_list(plan, 2);
    ask_match_add_request_invoices(run, plan);
    ask_match_add_list(plan, 3);
    if (plan->request.reason != 0u && plan->count >= BOOKS_MATCH_MEMBERS_MAX) plan->full = true;
    if (plan->full) args_fail(run->reader, "line_ids: a match holds at most 32 items.");
}

static bool ask_match_give(ask_match_plan *plan, const argpick_pair *pair) {
    books_match_member *member;
    if (pair->index == ASK_MATCH_KEY_REASON) {
        plan->request.reason_cents = pair->amount;
        plan->request.reason_cents_given = 1;
        return plan->request.reason != 0u;
    }
    member = ask_match_member(plan, ask_match_kinds[pair->index % ASK_MATCH_ID_LISTS], pair->number);
    if (member == NULL) return false;
    member->amount_cents = pair->amount;
    member->amount_given = 1;
    return true;
}

void ask_match_amounts_named(const ask_match_run *run, ask_match_plan *plan) {
    for (uint32_t index = 0; index < plan->amounts.used; index++) {
        const argpick_pair *pair = &plan->amounts.pairs[index];
        if (args_failing(run->reader)) return;
        if (ask_match_give(plan, pair)) continue;
        args_fail(run->reader, "amounts: ");
        args_put_shown(run->reader->text, pair->key, ARGS_ECHO_QUESTION);
        core_buf_put_str(run->reader->text, core_str_from_cstr(" is not an item of this match."));
    }
}
