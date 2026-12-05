#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

static books_answered accounts_of(const char *month, uint8_t given) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_READ);
    answered.month_day = lines_day(month);
    answered.month_given = given;
    return answered;
}

static bool world(void) {
    lines_account_seed main_account = {.label = "main", .iban = "BG80BNBG96611020345678", .kind = BOOKS_ACCOUNT_BANK,
                                       .currency = LINES_EUR, .opened = "2026-01-01"};
    return lines_open() && lines_account(&main_account) == 1;
}

static bool statement(uint8_t account, const char *from, const char *until, int64_t closing) {
    lines_statement_seed seed = {.account = account, .from = from, .until = until, .closing_cents = closing};
    return lines_statement(&seed) != 0u;
}

static bool statement_after(const char *from, const char *until, int64_t balance) {
    lines_statement_seed seed = {.account = 1, .from = from, .until = until, .opening_cents = balance, .closing_cents = balance};
    return lines_statement(&seed) != 0u;
}

static const char *november(uint8_t row) {
    books_answered answered = accounts_of("2026-11-01", 1);
    return lines_row(lines_says(&answered), row);
}

static void t_a_month_without_statements_has_a_gap_from_its_first_day(ctest_t *test) {
    books_answered answered = accounts_of("2026-11-01", 1);
    CHECK(test, world());
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Accounts: 1.\n"
                 "Account 1 main | bank | EUR | IBAN BG80BNBG96611020345678 | opened 2026-01-01 | no statement yet\n"
                 "  2026-11: no statement from 2026-11-01\n");
}

static void t_a_month_before_the_account_opened_is_not_active(ctest_t *test) {
    lines_account_seed late = {.label = "late", .kind = BOOKS_ACCOUNT_OTHER, .currency = LINES_EUR, .opened = "2026-12-05"};
    books_answered december = accounts_of("2026-12-01", 1);
    CHECK(test, world() && lines_account(&late) == 2);
    CHECK_EQ_STR(test, november(4), "  2026-11: not active");
    CHECK_EQ_STR(test, lines_row(lines_says(&december), 4), "  2026-12: no statement from 2026-12-05");
}

static void t_a_gap_in_the_middle_is_named(ctest_t *test) {
    CHECK(test, world() && statement(1, "2026-11-01", "2026-11-10", 0));
    CHECK(test, statement(1, "2026-11-16", "2026-11-30", 0));
    CHECK_EQ_STR(test, november(2), "  2026-11: no statement from 2026-11-11");
}

static void t_balances_that_do_not_chain_are_named(ctest_t *test) {
    CHECK(test, world() && statement(1, "2026-11-01", "2026-11-15", 0));
    CHECK(test, statement_after("2026-11-16", "2026-11-30", 9000));
    CHECK_EQ_STR(test, november(2), "  2026-11: balance does not chain at 2026-11-16");
}

static void t_an_incomplete_statement_shows_its_counts(ctest_t *test) {
    lines_account_seed leva = {.label = "leva", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_BGN, .opened = "2026-01-01"};
    lines_line_seed line = {.statement = 1, .booked = "2026-11-12", .amount_cents = 100, .seq = 1};
    CHECK(test, world() && statement(1, "2026-11-01", "2026-11-30", 300));
    CHECK(test, lines_line(&line) == 1);
    lines_book()->statements[0].n_lines = 2;
    CHECK_EQ_STR(test, november(2), "  2026-11: statement 1 incomplete (1 of 2 lines, 1.00 of 3.00 EUR)");
    CHECK(test, lines_account(&leva) == 2 && statement(2, "2026-11-01", "2026-11-30", 300));
    lines_book()->statements[1].n_lines = 1;
    CHECK_EQ_STR(test, november(4), "  2026-11: statement 2 incomplete (0 of 1 line, 0.00 of 3.00 BGN)");
}

static void t_a_complete_statement_without_file_is_named(ctest_t *test) {
    lines_line_seed line = {.statement = 1, .booked = "2026-11-12", .amount_cents = 100, .seq = 1};
    CHECK(test, world() && statement(1, "2026-11-01", "2026-11-30", 100));
    CHECK(test, lines_line(&line) == 1);
    lines_book()->statements[0].n_lines = 1;
    CHECK_EQ_STR(test, november(2), "  2026-11: statement 1 has no file");
    lines_book()->statements[0].file = 1;
    CHECK_EQ_STR(test, november(2), "  2026-11: covered");
}

static void t_an_account_closed_with_money_left_is_named(ctest_t *test) {
    lines_line_seed line = {.statement = 1, .booked = "2026-11-12", .amount_cents = -48075, .seq = 1};
    books_answered december = accounts_of("2026-12-01", 1);
    CHECK(test, world() && statement(1, "2026-11-01", "2026-11-20", -48075));
    CHECK(test, lines_line(&line) == 1);
    lines_book()->statements[0].n_lines = 1;
    lines_book()->statements[0].file = 1;
    lines_book()->accounts[0].closed_day = lines_day("2026-11-20");
    CHECK_EQ_STR(test, november(2), "  2026-11: closed with -480.75 EUR, not 0.00");
    CHECK_EQ_STR(test, lines_row(lines_says(&december), 2), "  2026-12: not active");
}

static void t_without_a_month_the_three_latest_are_shown(ctest_t *test) {
    books_answered answered = accounts_of("2026-12-01", 0);
    CHECK(test, world());
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 2), "  2026-10: no statement from 2026-10-01");
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 3), "  2026-11: no statement from 2026-11-01");
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 4), "  2026-12: no statement from 2026-12-01");
    CHECK_EQ_U64(test, lines_rows(lines_says(&answered)), 5);
}

static void t_an_empty_book_has_only_its_head(ctest_t *test) {
    books_answered answered = accounts_of("2026-12-01", 0);
    CHECK(test, lines_open());
    CHECK_EQ_STR(test, lines_says(&answered), "Accounts: 0.\n");
}

static bool fill_accounts(uint32_t first, uint32_t count) {
    lines_account_seed seed = {.kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR, .opened = "2026-01-01"};
    static const char *const labels[] = {"b2", "b3", "b4", "b5", "b6", "b7", "b8", "b9", "b10", "b11", "b12", "b13", "b14",
                                         "b15", "b16"};
    for (uint32_t place = first; place <= count; place++) {
        seed.label = labels[place - 2u];
        if (lines_account(&seed) != place) return false;
    }
    return true;
}

static void t_a_nearly_full_table_warns(ctest_t *test) {
    books_answered answered = accounts_of("2026-11-01", 1);
    const char *text;
    CHECK(test, world() && fill_accounts(2, 14));
    CHECK(test, strstr(lines_says(&answered), "Warning") == NULL);
    CHECK(test, fill_accounts(15, 15));
    text = lines_says(&answered);
    CHECK_EQ_STR(test, lines_row(text, lines_rows(text) - 1u), "Warning: the accounts of the bank books are 93 % full (15 of 16).");
    CHECK(test, fill_accounts(16, 16));
    text = lines_says(&answered);
    CHECK_EQ_STR(test, lines_row(text, lines_rows(text) - 1u), "Warning: the accounts of the bank books are 100 % full (16 of 16).");
    CHECK_EQ_U64(test, lines_rows(text), 1u + 16u * 2u + 1u);
}

CTEST_SUITE("view_lines_coverage",
            {"a_month_without_statements_has_a_gap_from_its_first_day",
             t_a_month_without_statements_has_a_gap_from_its_first_day},
            {"a_month_before_the_account_opened_is_not_active", t_a_month_before_the_account_opened_is_not_active},
            {"a_gap_in_the_middle_is_named", t_a_gap_in_the_middle_is_named},
            {"balances_that_do_not_chain_are_named", t_balances_that_do_not_chain_are_named},
            {"an_incomplete_statement_shows_its_counts", t_an_incomplete_statement_shows_its_counts},
            {"a_complete_statement_without_file_is_named", t_a_complete_statement_without_file_is_named},
            {"an_account_closed_with_money_left_is_named", t_an_account_closed_with_money_left_is_named},
            {"without_a_month_the_three_latest_are_shown", t_without_a_month_the_three_latest_are_shown},
            {"an_empty_book_has_only_its_head", t_an_empty_book_has_only_its_head},
            {"a_nearly_full_table_warns", t_a_nearly_full_table_warns})
