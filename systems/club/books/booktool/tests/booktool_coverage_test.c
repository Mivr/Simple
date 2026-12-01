#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { LABEL_BYTES = 24, NEARLY_FULL = 15, BELOW_WARNING = 14 };

static const char k_november[] = "{\"month\":\"2026-11\"}";
static char g_label[LABEL_BYTES];

static bool world(void) {
    return btfx_open(btfx_local("2026-12-18", 12, 0)) &&
           btfx_account("main", BANKBOOK_ACCOUNT_BANK, BTFX_EUR, "BG80BNBG96611020345678", "2026-01-01") == 1;
}

static const char *november_state(void) {
    return btfx_row(btfx_ok("list_bank_accounts", k_november), 2);
}

static void t_a_month_without_statements_has_a_gap_from_its_first_day(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_ok("list_bank_accounts", k_november),
                 "Accounts: 1.\n"
                 "Account 1 main | bank | EUR | IBAN BG80BNBG96611020345678 | opened 2026-01-01 | no statement yet\n"
                 "  2026-11: no statement from 2026-11-01\n");
}

static void t_a_month_before_the_account_opened_is_not_active(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_account("late", BANKBOOK_ACCOUNT_OTHER, BTFX_EUR, NULL, "2026-12-05") == 2);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("list_bank_accounts", k_november), 4), "  2026-11: not active");
    CHECK_EQ_STR(test, btfx_row(btfx_ok("list_bank_accounts", "{\"month\":\"2026-12\"}"), 4),
                 "  2026-12: no statement from 2026-12-05");
}

static void t_a_gap_in_the_middle_is_named(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-10", 0, 0, 0) == 1);
    CHECK(test, btfx_statement(1, "2026-11-16", "2026-11-30", 0, 0, 0) == 2);
    CHECK_EQ_STR(test, november_state(), "  2026-11: no statement from 2026-11-11");
    CHECK(test, btfx_statement(1, "2026-11-11", "2026-11-15", 0, 0, 0) == 3);
    CHECK(test, btfx_void_statement(3));
    CHECK_EQ_STR(test, november_state(), "  2026-11: no statement from 2026-11-11");
}

static void t_balances_that_do_not_chain_are_named(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-15", 0, 0, 0) == 1);
    CHECK(test, btfx_statement(1, "2026-11-16", "2026-11-30", 9000, 9000, 0) == 2);
    CHECK_EQ_STR(test, november_state(), "  2026-11: balance does not chain at 2026-11-16");
}

static void t_an_incomplete_statement_shows_its_counts(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-30", 0, 300, 2) == 1);
    CHECK(test, btfx_line(1, "2026-11-12", 100, 1) == 1);
    CHECK_EQ_STR(test, november_state(), "  2026-11: statement 1 incomplete (1 of 2 lines, 1.00 of 3.00 EUR)");
    CHECK(test, btfx_account("leva", BANKBOOK_ACCOUNT_BANK, BTFX_BGN, NULL, "2026-01-01") == 2);
    CHECK(test, btfx_statement(2, "2026-11-01", "2026-11-30", 0, 300, 1) == 2);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("list_bank_accounts", k_november), 4),
                 "  2026-11: statement 2 incomplete (0 of 1 line, 0.00 of 3.00 BGN)");
}

static void t_a_complete_statement_without_file_is_named(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-30", 0, 100, 1) == 1);
    CHECK(test, btfx_line(1, "2026-11-12", 100, 1) == 1);
    CHECK_EQ_STR(test, november_state(), "  2026-11: statement 1 has no file");
    CHECK(test, btfx_files(1) == 1 && btfx_attach(1, 1));
    CHECK_EQ_STR(test, november_state(), "  2026-11: covered");
}

static void t_an_account_closed_with_money_left_is_named(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_files(1) == 1);
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-20", 0, -48075, 1) == 1 && btfx_attach(1, 1));
    CHECK(test, btfx_line(1, "2026-11-12", -48075, 1) == 1);
    CHECK(test, btfx_close_account(1, "2026-11-20"));
    CHECK_EQ_STR(test, november_state(), "  2026-11: closed with -480.75 EUR, not 0.00");
    CHECK_EQ_STR(test, btfx_row(btfx_ok("list_bank_accounts", "{\"month\":\"2026-12\"}"), 2), "  2026-12: not active");
}

static void add_accounts(size_t count) {
    size_t position;
    for (position = 2; position <= count; position++) {
        snprintf(g_label, sizeof g_label, "bank-%zu", position);
        if (btfx_account(g_label, BANKBOOK_ACCOUNT_BANK, BTFX_EUR, NULL, "2026-01-01") == 0) return;
    }
}

static void t_a_nearly_full_table_warns(ctest_t *test) {
    const char *answer;
    CHECK(test, world());
    add_accounts(BELOW_WARNING);
    answer = btfx_ok("list_bank_accounts", k_november);
    CHECK(test, strstr(answer, "Warning") == NULL);
    CHECK(test, btfx_account("bank-15", BANKBOOK_ACCOUNT_BANK, BTFX_EUR, NULL, "2026-01-01") == NEARLY_FULL);
    answer = btfx_ok("list_bank_accounts", k_november);
    CHECK_EQ_STR(test, btfx_row(answer, btfx_rows(answer) - 1u),
                 "Warning: the accounts of the bank books are 93 % full (15 of 16).");
    CHECK(test, btfx_account("bank-16", BANKBOOK_ACCOUNT_BANK, BTFX_EUR, NULL, "2026-01-01") == 16);
    answer = btfx_ok("list_bank_accounts", NULL);
    CHECK_EQ_STR(test, btfx_row(answer, btfx_rows(answer) - 1u),
                 "Warning: the accounts of the bank books are 100 % full (16 of 16).");
    CHECK_EQ_U64(test, btfx_rows(answer), 1u + 16u * 4u + 1u);
}

CTEST_SUITE("booktool_coverage",
            {"a_month_without_statements_has_a_gap_from_its_first_day",
             t_a_month_without_statements_has_a_gap_from_its_first_day},
            {"a_month_before_the_account_opened_is_not_active", t_a_month_before_the_account_opened_is_not_active},
            {"a_gap_in_the_middle_is_named", t_a_gap_in_the_middle_is_named},
            {"balances_that_do_not_chain_are_named", t_balances_that_do_not_chain_are_named},
            {"an_incomplete_statement_shows_its_counts", t_an_incomplete_statement_shows_its_counts},
            {"a_complete_statement_without_file_is_named", t_a_complete_statement_without_file_is_named},
            {"an_account_closed_with_money_left_is_named", t_an_account_closed_with_money_left_is_named},
            {"a_nearly_full_table_warns", t_a_nearly_full_table_warns})
