#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static bool leva_lines(void) {
    bankbook_statement_t statement = bbfx_statement(2, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 0, 0);
    bankbook_line_t early = bbfx_line(2, bbfx_day("2026-10-03"), 19558, 1);
    bankbook_line_t late = bbfx_line(2, bbfx_day("2026-10-20"), -1, 2);
    early.account = 2;
    late.account = 2;
    return bbfx_put_statement(&g_fixture, &statement) == BBFX_ACCEPTED &&
           bbfx_put_line(&g_fixture, &early) == BBFX_ACCEPTED && bbfx_put_line(&g_fixture, &late) == BBFX_ACCEPTED;
}

static void t_accounts_are_listed_and_found_by_label(ctest_t *test) {
    const bankbook_account_t *listed[4];
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, bankbook_accounts(&g_book, listed, 4), 2);
    CHECK_EQ_U64(test, listed[1]->account, 2);
    CHECK_EQ_U64(test, bankbook_accounts(&g_book, listed, 1), 1);
    CHECK_EQ_U64(test, bankbook_accounts(&g_book, NULL, 4), 0);
    CHECK_EQ_U64(test, bankbook_account_by_label(&g_book, core_str_from_cstr("leva-bank")), 2);
    CHECK_EQ_U64(test, bankbook_account_by_label(&g_book, core_str_from_cstr("leva")), 0);
    CHECK(test, bankbook_account(&g_book, 3) == NULL);
    CHECK(test, bankbook_account(&g_book, 0) == NULL);
    CHECK(test, bankbook_account(NULL, 1) == NULL);
}

static void t_an_account_is_active_on_some_day_of_a_range(ctest_t *test) {
    bankbook_account_t closing = bbfx_account("main-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    CHECK(test, bbfx_october(&g_fixture));
    closing.account = 1;
    closing.closed_day = bbfx_day("2026-11-15");
    CHECK_EQ_U64(test, bbfx_put_account(&g_fixture, &closing), BBFX_ACCEPTED);
    CHECK(test, bankbook_active(&g_book, 1, bbfx_day("2025-12-01"), bbfx_day("2026-01-01")));
    CHECK(test, !bankbook_active(&g_book, 1, bbfx_day("2025-12-01"), bbfx_day("2025-12-31")));
    CHECK(test, bankbook_active(&g_book, 1, bbfx_day("2026-11-15"), bbfx_day("2026-12-31")));
    CHECK(test, !bankbook_active(&g_book, 1, bbfx_day("2026-11-16"), bbfx_day("2026-12-31")));
    CHECK(test, !bankbook_active(&g_book, 1, bbfx_day("2026-10-10"), bbfx_day("2026-10-01")));
    CHECK(test, !bankbook_active(&g_book, 3, bbfx_day("2026-10-01"), bbfx_day("2026-10-10")));
}

static void t_statements_of_an_account_come_by_first_day_then_id(ctest_t *test) {
    bankbook_statement_t late = bbfx_statement(1, bbfx_day("2026-11-01"), bbfx_day("2026-11-30"), 1, 1);
    bankbook_statement_t early = bbfx_statement(1, bbfx_day("2026-09-01"), bbfx_day("2026-09-30"), 2, 2);
    bankbook_statement_t same_day = bbfx_statement(1, bbfx_day("2026-09-01"), bbfx_day("2026-09-07"), 3, 3);
    uint16_t found[4];
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, leva_lines());
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &late), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &early), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &same_day), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statements_of(&g_book, 1, bbfx_day("2026-09-05"), bbfx_day("2026-11-01"), found, 4),
                 4);
    CHECK_EQ_U64(test, found[0], 4);
    CHECK_EQ_U64(test, found[1], 5);
    CHECK_EQ_U64(test, found[2], 1);
    CHECK_EQ_U64(test, found[3], 3);
    CHECK_EQ_U64(test, bankbook_statements_of(&g_book, 1, bbfx_day("2026-09-08"), bbfx_day("2026-12-01"), found, 2),
                 2);
    CHECK_EQ_U64(test, found[0], 4);
    CHECK_EQ_U64(test, found[1], 1);
    CHECK_EQ_U64(test, bankbook_statements_of(&g_book, 2, bbfx_day("2026-09-01"), bbfx_day("2026-09-30"), found, 4),
                 0);
}

static void t_lines_between_come_in_book_order_after_a_skip(ctest_t *test) {
    uint32_t found[8];
    size_t matched = 0;
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, leva_lines());
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 0, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 0, found, 8,
                                              &matched),
                 5);
    CHECK_EQ_U64(test, matched, 5);
    CHECK_EQ_U64(test, found[0], 1);
    CHECK_EQ_U64(test, found[1], 4);
    CHECK_EQ_U64(test, found[2], 2);
    CHECK_EQ_U64(test, found[3], 3);
    CHECK_EQ_U64(test, found[4], 5);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 0, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 2, found, 2,
                                              &matched),
                 2);
    CHECK_EQ_U64(test, found[0], 2);
    CHECK_EQ_U64(test, found[1], 3);
    CHECK_EQ_U64(test, matched, 5);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 2, bbfx_day("2026-10-04"), bbfx_day("2026-10-31"), 0, found, 8,
                                              &matched),
                 1);
    CHECK_EQ_U64(test, found[0], 5);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 1, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 9, found, 8,
                                              &matched),
                 0);
    CHECK_EQ_U64(test, matched, 3);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 1, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 0, NULL, 0,
                                              &matched),
                 0);
    CHECK_EQ_U64(test, matched, 3);
}

static void t_a_lev_line_has_its_euro_value_and_a_refused_currency_has_none(ctest_t *test) {
    bankbook_account_t dollars = bbfx_account("dollar-bank", BBFX_USD, bbfx_day("2026-01-01"));
    bankbook_statement_t statement = bbfx_statement(3, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 0, 0);
    bankbook_line_t line = bbfx_line(3, bbfx_day("2026-10-03"), 500, 1);
    int64_t euro = 0;
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, leva_lines());
    CHECK(test, bankbook_line_euro(&g_book, 1, &euro));
    CHECK_EQ_I64(test, euro, 25000);
    CHECK(test, bankbook_line_euro(&g_book, 4, &euro));
    CHECK_EQ_I64(test, euro, 10000);
    CHECK(test, bankbook_line_euro(&g_book, 5, &euro));
    CHECK_EQ_I64(test, euro, -1);
    CHECK_EQ_U64(test, bbfx_put_account(&g_fixture, &dollars), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &statement), BBFX_ACCEPTED);
    line.account = 3;
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &line), BBFX_ACCEPTED);
    CHECK(test, !bankbook_line_euro(&g_book, 6, &euro));
    CHECK(test, !bankbook_line_euro(&g_book, 7, &euro));
    CHECK(test, !bankbook_line_euro(&g_book, 1, NULL));
}

static void t_space_reports_used_and_free_counts(ctest_t *test) {
    bankbook_space_t space;
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, bankbook_space(&g_book, &space));
    CHECK_EQ_U64(test, space.accounts_used, 2);
    CHECK_EQ_U64(test, space.accounts_free, 14);
    CHECK_EQ_U64(test, space.statements_used, 1);
    CHECK_EQ_U64(test, space.statements_free, 1023);
    CHECK_EQ_U64(test, space.lines_used, 3);
    CHECK_EQ_U64(test, space.lines_free, 16381);
    CHECK_EQ_U64(test, space.pool_used, 0);
    CHECK_EQ_U64(test, space.pool_free, BANKBOOK_POOL_BYTES);
    CHECK(test, !bankbook_space(&g_book, NULL));
    CHECK(test, !bankbook_space(NULL, &space));
}

static void t_selectors_refuse_bad_input(ctest_t *test) {
    uint32_t lines = 0;
    int64_t sum = 0;
    size_t matched = 9;
    uint8_t ref[BANKBOOK_REF_BYTES];
    CHECK(test, bbfx_october(&g_fixture));
    bbfx_ref(1, ref);
    CHECK(test, bankbook_statement(&g_book, 2) == NULL);
    CHECK(test, bankbook_line(&g_book, 4) == NULL);
    CHECK(test, bankbook_line(&g_book, 0) == NULL);
    CHECK(test, !bankbook_statement_done(&g_book, 1, NULL, &sum));
    CHECK(test, !bankbook_statement_done(&g_book, 2, &lines, &sum));
    CHECK_EQ_U64(test, bankbook_line_by_ref(&g_book, 1, NULL, false), 0);
    CHECK_EQ_U64(test, bankbook_line_by_ref(NULL, 1, ref, false), 0);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 1, 5, 4, 0, &lines, 1, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 1, 1, 50000, 0, &lines, 1, NULL), 0);
    CHECK_EQ_U64(test, bankbook_text(NULL, 1, 1).len, 0);
}

CTEST_SUITE("bankbook_select",
    {"accounts_are_listed_and_found_by_label", t_accounts_are_listed_and_found_by_label},
    {"an_account_is_active_on_some_day_of_a_range", t_an_account_is_active_on_some_day_of_a_range},
    {"statements_of_an_account_come_by_first_day_then_id", t_statements_of_an_account_come_by_first_day_then_id},
    {"lines_between_come_in_book_order_after_a_skip", t_lines_between_come_in_book_order_after_a_skip},
    {"a_lev_line_has_its_euro_value_and_a_refused_currency_has_none",
     t_a_lev_line_has_its_euro_value_and_a_refused_currency_has_none},
    {"space_reports_used_and_free_counts", t_space_reports_used_and_free_counts},
    {"selectors_refuse_bad_input", t_selectors_refuse_bad_input})
