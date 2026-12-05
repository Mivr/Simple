#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"

static bool world(void) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = 1};
    vm_line_seed line = {.statement = 1, .booked = "2026-11-05", .amount_cents = 12500, .seq = 1, .kind = 1,
                         .name = "Sample Supplier", .reference = "ref 7"};
    return vm_open() && vm_account(&main_account) == 1 && vm_statement(&statement) == 1 && vm_line(&line) == 1;
}

static const char *says(const books_answered *answered, const char *tail) {
    bool is_error = false;
    static char kept[8192];
    core_str_t text;
    if (vm_deliver(answered, tail, (uint32_t)strlen(tail), false) != EVTEST_OK || !vm_rendered(&text, &is_error)) return "(no reply)";
    memcpy(kept, text.ptr, text.len);
    kept[text.len] = 0;
    return kept;
}

static void t_a_matched_transfer_lists_its_money_and_reason(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.count = 2;
    answered.match = vm_transfer(1, -12500, vm_day("2026-11-01"));
    CHECK_EQ_STR(test, says(&answered, "00000000\n00000000\n"),
                 "Matched 2 items as match 1: money 125.00 EUR, explained by reason own_transfer.\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | in transit (match 1)\n");
}

static void t_a_dissolved_match_lists_its_members(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.count = 2;
    answered.match = vm_transfer(1, -12500, vm_day("2026-11-01"));
    CHECK_EQ_STR(test, says(&answered, "00000000\n00000000\n"),
                 "Dissolved match 1.\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | in transit (match 1)\n"
                 "Reason own_transfer -125.00 EUR\n");
}

static void t_a_voided_line_shows_the_line(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.what = BOOKS_VOID_LINE;
    answered.subject = 1;
    answered.reason = 2;
    vm_book()->lines[0].line.void_reason = 2;
    CHECK_EQ_STR(test, says(&answered, ""),
                 "Voided line 1 (wrong_import).\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | voided (wrong_import)\n");
}

static void t_a_voided_statement_counts_its_lines(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.what = BOOKS_VOID_STATEMENT;
    answered.subject = 1;
    answered.reason = 1;
    CHECK_EQ_STR(test, says(&answered, ""),
                 "Voided statement 1 of main, 2026-11-01 to 2026-11-30, and its 1 line (duplicate).\n");
}

static void t_suggest_lists_the_items_of_the_month(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_SUGGEST, BOOKS_OUTCOME_READ);
    CHECK(test, world());
    answered.from_day = vm_day("2026-11-01");
    answered.to_day = vm_day("2026-11-30");
    answered.source = BOOKS_FROM_BANK;
    answered.count = 1;
    CHECK_EQ_STR(test, says(&answered, ""),
                 "Suggestions 2026-11: 1 item, 0 certain.\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | unmatched\n"
                 "  -> no suggestion\n");
}

static uint32_t invoice_match(void) {
    recon_member given[2] = {{.ref = 1, .kind = BOOKS_MEMBER_LINE, .amount_cents = 12500},
                             {.ref = 1, .kind = BOOKS_MEMBER_INVOICE, .amount_cents = 12500}};
    vm_invoices()->records[0].gross_cents = 12500;
    vm_invoices()->records[0].currency = VM_EUR;
    vm_invoices()->records[0].verdict = MONEY_INVOICES_VERDICT_INVOICE;
    vm_invoices()->n_records = 1;
    vm_matches()->invoice_allocated[0] = 12500;
    return vm_match_of(given, 2);
}

static void t_a_matched_invoice_is_listed_with_its_note(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_DONE);
    char tail[32];
    CHECK(test, world());
    answered.count = 2;
    answered.match = invoice_match();
    (void)snprintf(tail, sizeof tail, "00000000\n%08x\n", PLANNER_NOTE_BANK);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Matched 2 items as match 1: money 125.00 EUR, explained by invoice 1.\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | matched (match 1)\n"
                 "Invoice 1 | (supplier not read) | none | 125.00 EUR | now 0.00 EUR open\n"
                 "Invoice 1 is now marked paid by bank (it had no payment link).\n");
}

static void t_a_dissolved_invoice_is_listed_with_its_removal(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_DONE);
    char tail[32];
    CHECK(test, world());
    answered.count = 2;
    answered.match = invoice_match();
    vm_matches()->matches[0].flags |= RECON_MATCH_DISSOLVED;
    vm_matches()->line_allocated[0] = 0;
    vm_matches()->invoice_allocated[0] = 0;
    (void)snprintf(tail, sizeof tail, "00000000\n%08x\n", PLANNER_NOTE_REMOVED);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Dissolved match 1.\n"
                 "Line 1 | 2026-11-05 | main | 125.00 EUR | card_settlement | Sample Supplier | ref 7 | unmatched\n"
                 "Invoice 1 | (supplier not read) | none | 125.00 EUR | now 125.00 EUR open\n"
                 "Removed the payment link of invoice 1 (paid by bank, match 1).\n");
}

static void apply_tail(char *tail, uint32_t item, uint32_t outcome) {
    (void)snprintf(tail, 32, "%08x %08x\n", item, outcome);
}

static uint32_t fee_item(void) {
    return 0u | (uint32_t)PLANNER_CODE_FEE << 14;
}

static void t_an_apply_lists_its_made_match(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    recon_member given[2] = {{.ref = 1, .kind = BOOKS_MEMBER_LINE, .amount_cents = 12500},
                             {.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_FEE, .amount_cents = -12500}};
    char tail[32];
    CHECK(test, world());
    answered.month_day = vm_day("2026-11-01");
    answered.account = 1;
    answered.count = 1;
    answered.item = 1;
    apply_tail(tail, fee_item(), vm_match_of(given, 2));
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Applied certain suggestions for 2026-11 of main: 1 match made, 0 not made.\n"
                 "Match 1: line 1 125.00 EUR, reason fee (R3 fee row)\n"
                 "Still unmatched in 2026-11: 0 bank lines, 0.00 EUR; 0 cash entries, 0.00 EUR.\n");
}

static void t_an_apply_lists_a_failed_item(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    char tail[32];
    CHECK(test, world());
    answered.month_day = vm_day("2026-11-01");
    answered.count = 1;
    answered.item = 1;
    apply_tail(tail, fee_item(), 0x80000000u | (uint32_t)PLANNER_FAIL_VOIDED << 21);
    CHECK_EQ_STR(test, says(&answered, tail),
                 "Applied certain suggestions for 2026-11: 0 matches made, 1 not made.\n"
                 "Not made: line 1 125.00 EUR, reason fee: line 1 is voided.\n"
                 "Still unmatched in 2026-11: 1 bank line, 125.00 EUR; 0 cash entries, 0.00 EUR.\n");
}

CTEST_SUITE("view_match_scene",
            {"an_apply_lists_its_made_match", t_an_apply_lists_its_made_match},
            {"an_apply_lists_a_failed_item", t_an_apply_lists_a_failed_item},
            {"a_matched_invoice_is_listed_with_its_note", t_a_matched_invoice_is_listed_with_its_note},
            {"a_dissolved_invoice_is_listed_with_its_removal", t_a_dissolved_invoice_is_listed_with_its_removal},
            {"a_matched_transfer_lists_its_money_and_reason", t_a_matched_transfer_lists_its_money_and_reason},
            {"a_dissolved_match_lists_its_members", t_a_dissolved_match_lists_its_members},
            {"a_voided_line_shows_the_line", t_a_voided_line_shows_the_line},
            {"a_voided_statement_counts_its_lines", t_a_voided_statement_counts_its_lines},
            {"suggest_lists_the_items_of_the_month", t_suggest_lists_the_items_of_the_month})
