#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum { A_FILE = 21 };

static bankbook_coverage coverage;

static bool fresh_account(const char *opened, int32_t closed_day) {
    books_set_account account = bench_account("main-bank", BENCH_EUR, bench_day(opened));
    account.closed_day = closed_day;
    return bankbook_bench_open() && bench_put_account(&account) == BENCH_ACCEPTED;
}

static bool add(const char *from, const char *until, int64_t opening, int64_t closing) {
    books_submit_statement statement = bench_statement(1, bench_day(from), bench_day(until), (bench_balance){opening, closing});
    statement.file = A_FILE;
    return bench_put_statement(&statement) == BENCH_ACCEPTED;
}

static bool october(void) {
    return bankbook_coverage_of(bench_book(), 1, bench_day("2026-10-01"), &coverage);
}

static void t_a_complete_month_is_ok(ctest_t *test) {
    CHECK(test, bankbook_bench_open());
    CHECK(test, bench_october());
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.needed_from, bench_day("2026-10-01"));
    CHECK_EQ_U64(test, coverage.needed_to, bench_day("2026-10-31"));
    CHECK_EQ_U64(test, coverage.covered_days, 31);
    CHECK_EQ_U64(test, coverage.first_gap_day, 0);
    CHECK_EQ_I64(test, coverage.closing_cents, 122500);
    CHECK_EQ_U64(test, coverage.clean, 1);
    CHECK_EQ_U64(test, coverage.closed_not_zero, 0);
}

static void t_a_gap_at_the_start(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-10-03", "2026-10-31", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.first_gap_day, bench_day("2026-10-01"));
    CHECK_EQ_U64(test, coverage.covered_days, 29);
    CHECK_EQ_U64(test, coverage.clean, 0);
}

static void t_a_gap_in_the_middle(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-10-01", "2026-10-10", 0, 0));
    CHECK(test, add("2026-10-15", "2026-10-31", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.first_gap_day, bench_day("2026-10-11"));
    CHECK_EQ_U64(test, coverage.covered_days, 27);
    CHECK_EQ_U64(test, coverage.balance_break_day, 0);
}

static void t_a_gap_at_the_end(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-09-20", "2026-10-29", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.first_gap_day, bench_day("2026-10-30"));
    CHECK_EQ_U64(test, coverage.covered_days, 29);
    CHECK_EQ_I64(test, coverage.closing_cents, 0);
}

static void t_a_balance_break_names_the_later_statement(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", 0));
    CHECK(test, add("2026-10-16", "2026-10-31", 600, 600));
    CHECK(test, add("2026-10-01", "2026-10-15", 500, 500));
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.balance_break_day, bench_day("2026-10-16"));
    CHECK_EQ_U64(test, coverage.first_gap_day, 0);
    CHECK_EQ_I64(test, coverage.closing_cents, 600);
    CHECK_EQ_U64(test, coverage.clean, 0);
    CHECK(test, add("2026-09-01", "2026-09-30", 400, 400));
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.balance_break_day, bench_day("2026-10-01"));
}

static void t_an_incomplete_statement_and_one_without_a_file(ctest_t *test) {
    static books_line_put extra;
    books_submit_statement no_file = bench_statement(1, bench_day("2026-11-01"), bench_day("2026-11-30"), (bench_balance){0, 0});
    bench_line(&extra, bench_day("2026-10-30"), 700, 9);
    CHECK(test, bankbook_bench_open());
    CHECK(test, bench_october());
    CHECK_EQ_U64(test, bench_put_line(1, &extra), BENCH_ACCEPTED);
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.incomplete_statement, 1);
    CHECK_EQ_U64(test, coverage.no_file_statement, 0);
    CHECK_EQ_U64(test, coverage.clean, 0);
    no_file.opening_cents = 122500;
    no_file.closing_cents = 122500;
    CHECK_EQ_U64(test, bench_put_statement(&no_file), BENCH_ACCEPTED);
    CHECK(test, bankbook_coverage_of(bench_book(), 1, bench_day("2026-11-20"), &coverage));
    CHECK_EQ_U64(test, coverage.no_file_statement, 2);
    CHECK_EQ_U64(test, coverage.incomplete_statement, 0);
    CHECK_EQ_U64(test, coverage.balance_break_day, 0);
    CHECK_EQ_U64(test, coverage.clean, 0);
}

static void t_an_account_opened_and_closed_in_the_month_needs_only_its_days(ctest_t *test) {
    CHECK(test, fresh_account("2026-10-10", bench_day("2026-10-20")));
    CHECK(test, add("2026-10-10", "2026-10-20", 0, 0));
    CHECK(test, october());
    CHECK_EQ_U64(test, coverage.needed_from, bench_day("2026-10-10"));
    CHECK_EQ_U64(test, coverage.needed_to, bench_day("2026-10-20"));
    CHECK_EQ_U64(test, coverage.covered_days, 11);
    CHECK_EQ_U64(test, coverage.clean, 1);
    CHECK_EQ_U64(test, coverage.closed_not_zero, 0);
}

static void t_an_account_closed_not_at_zero_is_flagged(ctest_t *test) {
    CHECK(test, fresh_account("2026-01-01", bench_day("2026-10-20")));
    CHECK(test, add("2026-10-01", "2026-10-20", 300, 300));
    CHECK(test, october());
    CHECK_EQ_I64(test, coverage.closing_cents, 300);
    CHECK_EQ_U64(test, coverage.closed_not_zero, 1);
    CHECK_EQ_U64(test, coverage.clean, 1);
    CHECK(test, bankbook_coverage_of(bench_book(), 1, bench_day("2026-09-01"), &coverage));
    CHECK_EQ_U64(test, coverage.closed_not_zero, 0);
}

static void t_a_month_without_an_active_day_is_ok_and_false(ctest_t *test) {
    CHECK(test, fresh_account("2026-12-01", 0));
    CHECK(test, !october());
    CHECK_EQ_U64(test, coverage.clean, 1);
    CHECK_EQ_U64(test, coverage.needed_from, 0);
    CHECK_EQ_U64(test, coverage.needed_to, 0);
    CHECK(test, !bankbook_coverage_of(bench_book(), 2, bench_day("2026-12-01"), &coverage));
    CHECK(test, !bankbook_coverage_of(bench_book(), 1, 0, &coverage));
    CHECK(test, !bankbook_coverage_of(bench_book(), 1, bench_day("2026-12-01"), NULL));
    CHECK(test, !bankbook_coverage_of(NULL, 1, bench_day("2026-12-01"), &coverage));
}

CTEST_SUITE("bankbook_coverage",
    {"a_complete_month_is_ok", t_a_complete_month_is_ok},
    {"a_gap_at_the_start", t_a_gap_at_the_start},
    {"a_gap_in_the_middle", t_a_gap_in_the_middle},
    {"a_gap_at_the_end", t_a_gap_at_the_end},
    {"a_balance_break_names_the_later_statement", t_a_balance_break_names_the_later_statement},
    {"an_incomplete_statement_and_one_without_a_file", t_an_incomplete_statement_and_one_without_a_file},
    {"an_account_opened_and_closed_in_the_month_needs_only_its_days",
     t_an_account_opened_and_closed_in_the_month_needs_only_its_days},
    {"an_account_closed_not_at_zero_is_flagged", t_an_account_closed_not_at_zero_is_flagged},
    {"a_month_without_an_active_day_is_ok_and_false", t_a_month_without_an_active_day_is_ok_and_false})
