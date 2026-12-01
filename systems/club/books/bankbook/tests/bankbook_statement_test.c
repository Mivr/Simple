#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static bankbook_statement_t november(void) {
    bankbook_statement_t statement =
        bbfx_statement(1, bbfx_day("2026-11-01"), bbfx_day("2026-11-30"), 122500, 130000);
    statement.n_lines = 4;
    statement.source = BANKBOOK_SOURCE_FILE;
    statement.checksum[0] = 0xAB;
    statement.checksum[15] = 0xCD;
    return statement;
}

static uint8_t put(const bankbook_statement_t *statement) {
    return bbfx_put_statement(&g_fixture, statement);
}

static void t_a_new_statement_gets_the_next_id_and_a_retry_makes_nothing(ctest_t *test) {
    bankbook_statement_t statement = november();
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, g_book.n_statements, 2);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, 2)->statement, 2);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, 2)->closing_cents, 130000);
    statement.source = BANKBOOK_SOURCE_TYPED;
    statement.file = 12;
    CHECK_EQ_U64(test, put(&statement), BBFX_NOTHING);
    CHECK_EQ_U64(test, g_book.n_statements, 2);
}

static void t_a_file_is_attached_also_in_a_closed_month(ctest_t *test) {
    bankbook_statement_t statement = november();
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    CHECK(test, bbfx_close_month(&g_fixture, bbfx_day("2026-11-01")));
    statement.statement = 2;
    statement.file = 31;
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, 2)->file, 31);
    CHECK_EQ_U64(test, put(&statement), BBFX_NOTHING);
    statement.file = 32;
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, 2)->file, 32);
}

static void t_an_update_that_changes_more_than_the_file_is_refused(ctest_t *test) {
    bankbook_statement_t statement = november();
    bankbook_statement_t changed;
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    statement.statement = 2;
    changed = statement;
    changed.closing_cents++;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_CHANGED);
    changed = statement;
    changed.to_day--;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_CHANGED);
    changed = statement;
    changed.source = BANKBOOK_SOURCE_API;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_CHANGED);
    changed = statement;
    changed.source_file = 9;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_CHANGED);
    changed = statement;
    changed.checksum[3] = 1;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_CHANGED);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, 2)->closing_cents, 130000);
}

static void t_overlapping_statements_are_both_held(ctest_t *test) {
    bankbook_statement_t monthly = november();
    bankbook_statement_t weekly = bbfx_statement(1, bbfx_day("2026-11-02"), bbfx_day("2026-11-08"), 122500, 124000);
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&monthly), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put(&weekly), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, g_book.n_statements, 3);
}

static void t_bad_fields_and_unknown_ids_are_refused(ctest_t *test) {
    bankbook_statement_t statement = november();
    CHECK(test, bbfx_october(&g_fixture));
    statement.account = 0;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_FIELD);
    statement = november();
    statement.source = 4;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_FIELD);
    statement = november();
    statement.void_reason = 1;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_FIELD);
    statement = november();
    statement.reserved[6] = 1;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_FIELD);
    statement = november();
    statement.account = 3;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_UNKNOWN);
    statement = november();
    statement.statement = 5;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, g_book.n_statements, 1);
}

static void t_bad_days_inactive_days_and_bad_balances_are_refused(ctest_t *test) {
    bankbook_statement_t statement = november();
    CHECK(test, bbfx_october(&g_fixture));
    statement.from_day = BANKBOOK_DAY_MIN - 1;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_DATE);
    statement = november();
    statement.to_day = statement.from_day - 1;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_DATE);
    statement = bbfx_statement(1, bbfx_day("2026-01-01"), bbfx_day("2027-02-05"), 0, 0);
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_DATE);
    statement.to_day--;
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    statement = bbfx_statement(1, bbfx_day("2025-12-31"), bbfx_day("2026-01-05"), 0, 0);
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_NOT_ACTIVE);
    statement = november();
    statement.opening_cents = BANKBOOK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_AMOUNT);
    statement.opening_cents = -BANKBOOK_BALANCE_MAX_CENTS;
    statement.closing_cents = BANKBOOK_NO_BALANCE;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_BAD_AMOUNT);
    statement.closing_cents = BANKBOOK_BALANCE_MAX_CENTS;
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
}

static void t_a_statement_touching_a_closed_month_is_refused(ctest_t *test) {
    bankbook_statement_t statement = bbfx_statement(1, bbfx_day("2026-09-25"), bbfx_day("2026-10-05"), 9, 9);
    ev_t out[BBFX_FACTS_CAP];
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, bbfx_close_month(&g_fixture, bbfx_day("2026-09-01")));
    CHECK_EQ_U64(test, bbfx_run(&g_fixture, BANKBOOK_PUT_STATEMENT, &statement, sizeof statement, out), 1);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).reason, BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).day, bbfx_day("2026-09-25"));
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).command, BANKBOOK_PUT_STATEMENT);
    statement.from_day = bbfx_day("2026-10-01");
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    CHECK(test, bbfx_reopen_month(&g_fixture, bbfx_day("2026-09-01")));
    statement.from_day = bbfx_day("2026-09-25");
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
}

static void t_a_retry_in_a_closed_month_makes_nothing(ctest_t *test) {
    bankbook_statement_t statement = november();
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&statement), BBFX_ACCEPTED);
    CHECK(test, bbfx_close_month(&g_fixture, bbfx_day("2026-11-01")));
    CHECK_EQ_U64(test, put(&statement), BBFX_NOTHING);
    statement.n_lines++;
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_CLOSED);
}

CTEST_SUITE("bankbook_statement",
    {"a_new_statement_gets_the_next_id_and_a_retry_makes_nothing",
     t_a_new_statement_gets_the_next_id_and_a_retry_makes_nothing},
    {"a_file_is_attached_also_in_a_closed_month", t_a_file_is_attached_also_in_a_closed_month},
    {"an_update_that_changes_more_than_the_file_is_refused", t_an_update_that_changes_more_than_the_file_is_refused},
    {"overlapping_statements_are_both_held", t_overlapping_statements_are_both_held},
    {"bad_fields_and_unknown_ids_are_refused", t_bad_fields_and_unknown_ids_are_refused},
    {"bad_days_inactive_days_and_bad_balances_are_refused", t_bad_days_inactive_days_and_bad_balances_are_refused},
    {"a_statement_touching_a_closed_month_is_refused", t_a_statement_touching_a_closed_month_is_refused},
    {"a_retry_in_a_closed_month_makes_nothing", t_a_retry_in_a_closed_month_makes_nothing})
