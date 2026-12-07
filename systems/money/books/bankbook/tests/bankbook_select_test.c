#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static bool october(void) {
    return bankbook_bench_open() && bench_october();
}

static bool leva_lines(void) {
    books_submit_statement statement = bench_statement(2, bench_day("2026-10-01"), bench_day("2026-10-31"), (bench_balance){0, 0});
    static books_line_put early;
    static books_line_put late;
    bench_line(&early, bench_day("2026-10-03"), 19558, 1);
    bench_line(&late, bench_day("2026-10-20"), -1, 2);
    return bench_put_statement(&statement) == BENCH_ACCEPTED && bench_put_line(2, &early) == BENCH_ACCEPTED &&
           bench_put_line(2, &late) == BENCH_ACCEPTED;
}

static bool active(uint8_t account, const char *from, const char *until) {
    bankbook_range range = {.account = account, .from_day = bench_day(from), .to_day = bench_day(until)};
    return bankbook_active(bench_book(), &range);
}

static void t_accounts_are_found_by_id_and_by_label(ctest_t *test) {
    CHECK(test, october());
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 2)->account, 2);
    CHECK_EQ_U64(test, bankbook_account_by_label(bench_book(), core_str_from_cstr("leva-bank")), 2);
    CHECK_EQ_U64(test, bankbook_account_by_label(bench_book(), core_str_from_cstr("leva")), 0);
    CHECK_EQ_U64(test, bankbook_account_by_label(bench_book(), core_str_from_cstr("")), 0);
    CHECK_EQ_U64(test, bankbook_account_by_label(NULL, core_str_from_cstr("leva-bank")), 0);
    CHECK(test, bankbook_account(bench_book(), 3) == NULL);
    CHECK(test, bankbook_account(bench_book(), 0) == NULL);
    CHECK(test, bankbook_account(NULL, 1) == NULL);
}

static void t_an_account_is_active_on_some_day_of_a_range(ctest_t *test) {
    books_set_account closing = bankbook_bench_change(1, BOOKS_ACCOUNT_GIVEN_CLOSED);
    CHECK(test, october());
    closing.closed_day = bench_day("2026-11-15");
    CHECK_EQ_U64(test, bench_put_account(&closing), BENCH_ACCEPTED);
    CHECK(test, active(1, "2025-12-01", "2026-01-01"));
    CHECK(test, !active(1, "2025-12-01", "2025-12-31"));
    CHECK(test, active(1, "2026-11-15", "2026-12-31"));
    CHECK(test, !active(1, "2026-11-16", "2026-12-31"));
    CHECK(test, !active(1, "2026-10-10", "2026-10-01"));
    CHECK(test, !active(3, "2026-10-01", "2026-10-10"));
    CHECK(test, !bankbook_active(bench_book(), NULL));
}

static uint16_t found_statements[4];

static size_t statements_of(uint8_t account, const char *from, const char *until, size_t cap) {
    bankbook_range range = {.account = account, .from_day = bench_day(from), .to_day = bench_day(until)};
    return bankbook_statements_of(bench_book(), &range, cap == 0u ? NULL : found_statements, cap == 0u ? 4u : cap);
}

static void t_statements_of_an_account_come_by_first_day_then_id(ctest_t *test) {
    books_submit_statement late = bench_statement(1, bench_day("2026-11-01"), bench_day("2026-11-30"), (bench_balance){1, 1});
    books_submit_statement early = bench_statement(1, bench_day("2026-09-01"), bench_day("2026-09-30"), (bench_balance){2, 2});
    books_submit_statement same_day = bench_statement(1, bench_day("2026-09-01"), bench_day("2026-09-07"), (bench_balance){3, 3});
    CHECK(test, october());
    CHECK(test, leva_lines());
    CHECK_EQ_U64(test, bench_put_statement(&late), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_put_statement(&early), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_put_statement(&same_day), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, statements_of(1, "2026-09-05", "2026-11-01", 4), 4);
    CHECK_EQ_U64(test, found_statements[0], 4);
    CHECK_EQ_U64(test, found_statements[1], 5);
    CHECK_EQ_U64(test, found_statements[2], 1);
    CHECK_EQ_U64(test, found_statements[3], 3);
    CHECK_EQ_U64(test, statements_of(1, "2026-09-08", "2026-12-01", 2), 2);
    CHECK_EQ_U64(test, found_statements[0], 4);
    CHECK_EQ_U64(test, found_statements[1], 1);
    CHECK_EQ_U64(test, statements_of(2, "2026-09-01", "2026-09-30", 4), 0);
    CHECK_EQ_U64(test, statements_of(1, "2026-09-01", "2026-09-30", 0), 0);
}

static size_t lines_between(uint8_t account, const char *from, bankbook_page *page) {
    bankbook_range range = {.account = account, .from_day = bench_day(from), .to_day = bench_day("2026-10-31")};
    return bankbook_lines_between(bench_book(), &range, page);
}

static void t_lines_between_come_in_book_order_after_a_skip(ctest_t *test) {
    uint32_t found[8];
    bankbook_page page = {.skip = 0, .lines = found, .cap = 8, .matched = 0};
    CHECK(test, october());
    CHECK(test, leva_lines());
    CHECK_EQ_U64(test, lines_between(0, "2026-10-01", &page), 5);
    CHECK_EQ_U64(test, page.matched, 5);
    CHECK_EQ_U64(test, found[0], 1);
    CHECK_EQ_U64(test, found[1], 4);
    CHECK_EQ_U64(test, found[2], 2);
    CHECK_EQ_U64(test, found[3], 3);
    CHECK_EQ_U64(test, found[4], 5);
    page.skip = 2;
    page.cap = 2;
    CHECK_EQ_U64(test, lines_between(0, "2026-10-01", &page), 2);
    CHECK_EQ_U64(test, found[0], 2);
    CHECK_EQ_U64(test, found[1], 3);
    CHECK_EQ_U64(test, page.matched, 5);
    page.skip = 0;
    page.cap = 8;
    CHECK_EQ_U64(test, lines_between(2, "2026-10-04", &page), 1);
    CHECK_EQ_U64(test, found[0], 5);
    page.skip = 9;
    CHECK_EQ_U64(test, lines_between(1, "2026-10-01", &page), 0);
    CHECK_EQ_U64(test, page.matched, 3);
    page.lines = NULL;
    page.skip = 0;
    CHECK_EQ_U64(test, lines_between(1, "2026-10-01", &page), 0);
    CHECK_EQ_U64(test, page.matched, 0);
}

static void t_a_lev_line_has_its_euro_value_and_a_refused_currency_has_none(ctest_t *test) {
    books_set_account dollars = bench_account("dollar-bank", BENCH_USD, bench_day("2026-01-01"));
    books_submit_statement statement = bench_statement(3, bench_day("2026-10-01"), bench_day("2026-10-31"), (bench_balance){0, 0});
    static books_line_put line;
    int64_t euro = 0;
    bench_line(&line, bench_day("2026-10-03"), 500, 1);
    CHECK(test, october());
    CHECK(test, leva_lines());
    CHECK(test, bankbook_line_euro(bench_book(), 1, &euro));
    CHECK_EQ_I64(test, euro, 25000);
    CHECK(test, bankbook_line_euro(bench_book(), 4, &euro));
    CHECK_EQ_I64(test, euro, 10000);
    CHECK(test, bankbook_line_euro(bench_book(), 5, &euro));
    CHECK_EQ_I64(test, euro, -1);
    CHECK_EQ_U64(test, bench_put_account(&dollars), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_put_statement(&statement), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_put_line(3, &line), BENCH_ACCEPTED);
    CHECK(test, !bankbook_line_euro(bench_book(), 6, &euro));
    CHECK(test, !bankbook_line_euro(bench_book(), 7, &euro));
    CHECK(test, !bankbook_line_euro(bench_book(), 1, NULL));
}

static void t_space_reports_used_and_free_counts(ctest_t *test) {
    bankbook_space space;
    CHECK(test, october());
    CHECK(test, bankbook_space_of(bench_book(), &space));
    CHECK_EQ_U64(test, space.accounts_used, 2);
    CHECK_EQ_U64(test, space.accounts_free, 14);
    CHECK_EQ_U64(test, space.statements_used, 1);
    CHECK_EQ_U64(test, space.statements_free, 1023);
    CHECK_EQ_U64(test, space.lines_used, 3);
    CHECK_EQ_U64(test, space.lines_free, 16381);
    CHECK_EQ_U64(test, space.pool_used, 0);
    CHECK_EQ_U64(test, space.pool_free, BANKBOOK_POOL_BYTES);
    CHECK(test, !bankbook_space_of(bench_book(), NULL));
    CHECK(test, !bankbook_space_of(NULL, &space));
}

static void t_selectors_refuse_bad_input(ctest_t *test) {
    uint32_t lines = 0;
    int64_t sum = 0;
    uint8_t ref[BOOKS_REF_BYTES];
    bankbook_range backwards = {.account = 1, .from_day = 5, .to_day = 4};
    bankbook_page page = {.skip = 0, .lines = &lines, .cap = 1, .matched = 9};
    CHECK(test, october());
    bench_ref(1, ref);
    CHECK(test, bankbook_statement(bench_book(), 2) == NULL);
    CHECK(test, bankbook_line_of(bench_book(), 4) == NULL);
    CHECK(test, bankbook_line_of(bench_book(), 0) == NULL);
    CHECK(test, !bankbook_statement_done(bench_book(), 1, NULL, &sum));
    CHECK(test, !bankbook_statement_done(bench_book(), 2, &lines, &sum));
    CHECK_EQ_U64(test, bankbook_line_by_ref(bench_book(), 1, NULL, false), 0);
    CHECK_EQ_U64(test, bankbook_line_by_ref(NULL, 1, ref, false), 0);
    CHECK_EQ_U64(test, bankbook_lines_between(bench_book(), &backwards, &page), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    CHECK_EQ_U64(test, bankbook_lines_between(bench_book(), &backwards, NULL), 0);
    CHECK_EQ_U64(test, bankbook_lines_between(bench_book(), NULL, &page), 0);
    CHECK_EQ_U64(test, bankbook_text(NULL, 1, 1).len, 0);
}

CTEST_SUITE("bankbook_select",
    {"accounts_are_found_by_id_and_by_label", t_accounts_are_found_by_id_and_by_label},
    {"an_account_is_active_on_some_day_of_a_range", t_an_account_is_active_on_some_day_of_a_range},
    {"statements_of_an_account_come_by_first_day_then_id", t_statements_of_an_account_come_by_first_day_then_id},
    {"lines_between_come_in_book_order_after_a_skip", t_lines_between_come_in_book_order_after_a_skip},
    {"a_lev_line_has_its_euro_value_and_a_refused_currency_has_none",
     t_a_lev_line_has_its_euro_value_and_a_refused_currency_has_none},
    {"space_reports_used_and_free_counts", t_space_reports_used_and_free_counts},
    {"selectors_refuse_bad_input", t_selectors_refuse_bad_input})
