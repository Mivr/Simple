#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

enum { KIND_FEE = 2 };

static bool world(void) {
    lines_account_seed account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR, .opened = "2026-01-01"};
    lines_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30"};
    lines_line_seed big = {.statement = 1, .booked = "2026-11-03", .amount_cents = INT64_MAX, .seq = 1, .kind = KIND_FEE};
    lines_line_seed small = {.statement = 1, .booked = "2026-11-04", .amount_cents = INT64_MIN + 1, .seq = 2, .kind = KIND_FEE};
    return lines_open() && lines_account(&account) == 1 && lines_statement(&statement) == 1 && lines_line(&big) == 1 &&
           lines_line(&small) == 2;
}

static books_answered november(uint8_t source) {
    books_answered answered = lines_listing(source, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    answered.month_day = lines_day("2026-11-01");
    answered.month_given = 1;
    return answered;
}

static void t_stored_sums_of_the_largest_lines_saturate(ctest_t *test) {
    books_answered answered = november(BOOKS_FROM_BANK);
    lines_line_seed more = {.statement = 1, .booked = "2026-11-05", .amount_cents = INT64_MAX, .seq = 3, .kind = KIND_FEE};
    CHECK(test, world() && lines_line(&more) == 3);
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 0),
                 "Bank lines 2026-11: 3 lines, in 92233720368547758.07 EUR, out -92233720368547758.07 EUR; unmatched 3, "
                 "92233720368547758.07 EUR.");
}

static void t_a_stored_amount_of_the_widest_sign_is_written(ctest_t *test) {
    books_answered answered = november(BOOKS_FROM_BANK);
    CHECK(test, world());
    lines_book()->lines[1].line.amount_cents = INT64_MIN;
    CHECK(test, strstr(lines_says(&answered), "| -92233720368547758.08 EUR |") != NULL);
}

static void bump_counts(void) {
    lines_book()->n_accounts = UINT32_MAX;
    lines_book()->n_statements = UINT32_MAX;
    lines_book()->n_lines = UINT32_MAX;
    lines_book()->pool_used = UINT32_MAX;
    lines_matches()->n_matches = UINT32_MAX;
    lines_matches()->n_members = UINT32_MAX;
    lines_ledger()->n_entries = UINT32_MAX;
    lines_ledger()->pool_used = UINT32_MAX;
}

static bool reads_with(const books_answered *answered, const char *expected) {
    return strstr(lines_says(answered), expected) != NULL;
}

static void t_stored_counts_past_the_tables_are_read_as_the_tables(ctest_t *test) {
    books_answered accounts = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_READ);
    CHECK(test, world());
    accounts.month_day = lines_day("2026-11-01");
    bump_counts();
    CHECK(test, reads_with(&accounts, "Accounts: 16.\n"));
    accounts = november(BOOKS_FROM_BANK);
    CHECK(test, reads_with(&accounts, "Bank lines 2026-11"));
    accounts = november(BOOKS_FROM_CASH);
    CHECK(test, reads_with(&accounts, "Cash entries 2026-11"));
}

static void t_a_stored_text_past_its_pool_is_left_out(ctest_t *test) {
    books_answered answered = november(BOOKS_FROM_BANK);
    CHECK(test, world());
    lines_book()->lines[0].line.name_len = 100;
    lines_book()->lines[0].text_at[0] = UINT32_MAX;
    lines_book()->lines[0].line.reference_len = 255;
    lines_book()->lines[0].text_at[1] = BANKBOOK_POOL_BYTES - 1u;
    CHECK(test, strstr(lines_row(lines_says(&answered), 1), "| fee | unmatched") != NULL);
}

static void t_a_stored_member_chain_that_loops_ends(ctest_t *test) {
    books_answered answered = november(BOOKS_FROM_BANK);
    uint32_t first[1] = {1};
    CHECK(test, world() && lines_match(first, 1, true) == 1);
    lines_matches()->members[0].next = 1;
    lines_matches()->matches[0].flags = RECON_MATCH_BALANCED;
    CHECK(test, strstr(lines_says(&answered), "Line 1 |") != NULL);
}

static void t_stored_labels_and_ibans_past_their_limits_are_cut(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_READ);
    CHECK(test, world());
    answered.month_day = lines_day("2026-11-01");
    answered.month_given = 1;
    lines_book()->accounts[0].label_len = 255;
    lines_book()->accounts[0].iban_len = 255;
    CHECK(test, strncmp(lines_row(lines_says(&answered), 1), "Account 1 ", 10) == 0);
}

static void t_a_stored_unknown_kind_and_currency_have_numbers(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_SET_ACCOUNT, BOOKS_OUTCOME_UNCHANGED);
    CHECK(test, world());
    answered.account = 1;
    lines_book()->accounts[0].kind = 9;
    lines_book()->accounts[0].currency = 123;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1),
                 "Account 1 main | kind 9 | currency 123 | opened 2026-01-01 | last balance 0.00 currency 123 (no euro value) on "
                 "2026-11-30");
}

CTEST_SUITE("view_lines_stored",
            {"stored_sums_of_the_largest_lines_saturate", t_stored_sums_of_the_largest_lines_saturate},
            {"a_stored_amount_of_the_widest_sign_is_written", t_a_stored_amount_of_the_widest_sign_is_written},
            {"stored_counts_past_the_tables_are_read_as_the_tables", t_stored_counts_past_the_tables_are_read_as_the_tables},
            {"a_stored_text_past_its_pool_is_left_out", t_a_stored_text_past_its_pool_is_left_out},
            {"a_stored_member_chain_that_loops_ends", t_a_stored_member_chain_that_loops_ends},
            {"stored_labels_and_ibans_past_their_limits_are_cut", t_stored_labels_and_ibans_past_their_limits_are_cut},
            {"a_stored_unknown_kind_and_currency_have_numbers", t_a_stored_unknown_kind_and_currency_have_numbers})
