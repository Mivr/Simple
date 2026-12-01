#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

enum { A_FILE = 21 };

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};
static bankbook_coverage_t g_coverage;

static bool fresh_account(const char *opened, int32_t closed_day) {
    bankbook_account_t account = bbfx_account("main-bank", BBFX_EUR, bbfx_day(opened));
    account.closed_day = closed_day;
    bbfx_reset(&g_fixture);
    return bbfx_put_account(&g_fixture, &account) == BBFX_ACCEPTED;
}

static bool add(const char *from, const char *to, int64_t opening, int64_t closing) {
    bankbook_statement_t statement = bbfx_statement(1, bbfx_day(from), bbfx_day(to), opening, closing);
    statement.file = A_FILE;
    return bbfx_put_statement(&g_fixture, &statement) == BBFX_ACCEPTED;
}

static bool october(void) {
    return bankbook_coverage(&g_book, 1, bbfx_day("2026-10-01"), &g_coverage);
}

static void t_a_complete_month_is_ok(ctest_t *test) {
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.needed_from, bbfx_day("2026-10-01"));
    CHECK_EQ_U64(test, g_coverage.needed_to, bbfx_day("2026-10-31"));
    CHECK_EQ_U64(test, g_coverage.covered_days, 31);
    CHECK_EQ_U64(test, g_coverage.first_gap_day, 0);
    CHECK_EQ_I64(test, g_coverage.closing_cents, 122500);
    CHECK_EQ_U64(test, g_coverage.ok, 1);
    CHECK_EQ_U64(test, g_coverage.closed_not_zero, 0);
}

static void t_a_gap_at_the_start_in_the_middle_and_at_the_end(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-10-03", "2026-10-31", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.first_gap_day, bbfx_day("2026-10-01"));
    CHECK_EQ_U64(test, g_coverage.covered_days, 29);
    CHECK_EQ_U64(test, g_coverage.ok, 0);
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-10-01", "2026-10-10", 0, 0));
    CHECK(test, add("2026-10-15", "2026-10-31", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.first_gap_day, bbfx_day("2026-10-11"));
    CHECK_EQ_U64(test, g_coverage.covered_days, 27);
    CHECK_EQ_U64(test, g_coverage.balance_break_day, 0);
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-09-20", "2026-10-29", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.first_gap_day, bbfx_day("2026-10-30"));
    CHECK_EQ_U64(test, g_coverage.covered_days, 29);
    CHECK_EQ_I64(test, g_coverage.closing_cents, 0);
}

static void t_a_balance_break_names_the_later_statement(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-10-16", "2026-10-31", 600, 600));
    CHECK(test, add("2026-10-01", "2026-10-15", 500, 500));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.balance_break_day, bbfx_day("2026-10-16"));
    CHECK_EQ_U64(test, g_coverage.first_gap_day, 0);
    CHECK_EQ_I64(test, g_coverage.closing_cents, 600);
    CHECK_EQ_U64(test, g_coverage.ok, 0);
    CHECK(test, add("2026-09-01", "2026-09-30", 400, 400));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.balance_break_day, bbfx_day("2026-10-01"));
}

static void t_an_incomplete_statement_and_one_without_a_file(ctest_t *test) {
    bankbook_line_t extra = bbfx_line(1, bbfx_day("2026-10-30"), 700, 9);
    bankbook_statement_t no_file = bbfx_statement(1, bbfx_day("2026-11-01"), bbfx_day("2026-11-30"), 0, 0);
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &extra), BBFX_ACCEPTED);
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.incomplete_statement, 1);
    CHECK_EQ_U64(test, g_coverage.no_file_statement, 0);
    CHECK_EQ_U64(test, g_coverage.ok, 0);
    no_file.opening_cents = 122500;
    no_file.closing_cents = 122500;
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &no_file), BBFX_ACCEPTED);
    CHECK(test, bankbook_coverage(&g_book, 1, bbfx_day("2026-11-20"), &g_coverage));
    CHECK_EQ_U64(test, g_coverage.no_file_statement, 2);
    CHECK_EQ_U64(test, g_coverage.incomplete_statement, 0);
    CHECK_EQ_U64(test, g_coverage.balance_break_day, 0);
    CHECK_EQ_U64(test, g_coverage.ok, 0);
}

static void t_an_account_opened_and_closed_in_the_month_needs_only_its_days(ctest_t *test) {
    CHECK(test, fresh_account("2026-10-10", bbfx_day("2026-10-20")));
    CHECK(test, add("2026-10-10", "2026-10-20", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, g_coverage.needed_from, bbfx_day("2026-10-10"));
    CHECK_EQ_U64(test, g_coverage.needed_to, bbfx_day("2026-10-20"));
    CHECK_EQ_U64(test, g_coverage.covered_days, 11);
    CHECK_EQ_U64(test, g_coverage.ok, 1);
    CHECK_EQ_U64(test, g_coverage.closed_not_zero, 0);
}

static void t_an_account_closed_not_at_zero_is_flagged(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", bbfx_day("2026-10-20")));
    CHECK(test, add("2026-10-01", "2026-10-20", 300, 300));
    CHECK(test, october());
    CHECK_EQ_I64(test, g_coverage.closing_cents, 300);
    CHECK_EQ_U64(test, g_coverage.closed_not_zero, 1);
    CHECK_EQ_U64(test, g_coverage.ok, 1);
    CHECK(test, bankbook_coverage(&g_book, 1, bbfx_day("2026-09-01"), &g_coverage));
    CHECK_EQ_U64(test, g_coverage.closed_not_zero, 0);
}

static void t_a_month_without_an_active_day_is_ok_and_false(ctest_t *test) {
    CHECK(test, fresh_account("2026-12-01", 0));
    CHECK(test, !october());
    CHECK_EQ_U64(test, g_coverage.ok, 1);
    CHECK_EQ_U64(test, g_coverage.needed_from, 0);
    CHECK_EQ_U64(test, g_coverage.needed_to, 0);
    CHECK(test, !bankbook_coverage(&g_book, 2, bbfx_day("2026-12-01"), &g_coverage));
    CHECK(test, !bankbook_coverage(&g_book, 1, 0, &g_coverage));
    CHECK(test, !bankbook_coverage(&g_book, 1, bbfx_day("2026-12-01"), NULL));
    CHECK(test, !bankbook_coverage(NULL, 1, bbfx_day("2026-12-01"), &g_coverage));
}

CTEST_SUITE("bankbook_coverage",
    {"a_complete_month_is_ok", t_a_complete_month_is_ok},
    {"a_gap_at_the_start_in_the_middle_and_at_the_end", t_a_gap_at_the_start_in_the_middle_and_at_the_end},
    {"a_balance_break_names_the_later_statement", t_a_balance_break_names_the_later_statement},
    {"an_incomplete_statement_and_one_without_a_file", t_an_incomplete_statement_and_one_without_a_file},
    {"an_account_opened_and_closed_in_the_month_needs_only_its_days",
     t_an_account_opened_and_closed_in_the_month_needs_only_its_days},
    {"an_account_closed_not_at_zero_is_flagged", t_an_account_closed_not_at_zero_is_flagged},
    {"a_month_without_an_active_day_is_ok_and_false", t_a_month_without_an_active_day_is_ok_and_false})
