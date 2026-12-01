#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static bankbook_line_t fourth(void) {
    bankbook_line_t line = bbfx_line(1, bbfx_day("2026-10-25"), -1200, 4);
    line.seq = 4;
    line.balance_cents = 121300;
    return line;
}

static uint8_t put(const bankbook_line_t *line) {
    return bbfx_put_line(&g_fixture, line);
}

static void t_a_new_line_gets_the_next_id(ctest_t *test) {
    bankbook_line_t line = fourth();
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&line), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, g_book.n_lines, 4);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 4)->line, 4);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 4)->balance_cents, 121300);
    CHECK_EQ_U64(test, bankbook_line_by_ref(&g_book, 1, line.bank_ref, false), 4);
}

static void t_an_equal_line_from_an_overlapping_statement_makes_nothing(ctest_t *test) {
    bankbook_statement_t weekly = bbfx_statement(1, bbfx_day("2026-10-08"), bbfx_day("2026-10-14"), 125000, 121000);
    bankbook_line_t again = bbfx_line(2, bbfx_day("2026-10-10"), -4000, 2);
    CHECK(test, bbfx_october(&g_fixture));
    weekly.n_lines = 1;
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &weekly), BBFX_ACCEPTED);
    again.seq = 1;
    CHECK_EQ_U64(test, put(&again), BBFX_NOTHING);
    CHECK_EQ_U64(test, g_book.n_lines, 3);
    again.amount_cents = -4001;
    CHECK_EQ_U64(test, put(&again), BANKBOOK_REJECT_CHANGED);
    again.amount_cents = -4000;
    again.kind = BANKBOOK_KIND_FEE;
    CHECK_EQ_U64(test, put(&again), BANKBOOK_REJECT_CHANGED);
    again.kind = BANKBOOK_KIND_TRANSFER_OUT;
    again.name_len = 3;
    CHECK_EQ_U64(test, put(&again), BANKBOOK_REJECT_CHANGED);
}

static void t_an_aggregate_and_a_single_line_with_one_ref_are_two_lines(ctest_t *test) {
    bankbook_line_t aggregate = bbfx_line(1, bbfx_day("2026-10-03"), 25000, 1);
    CHECK(test, bbfx_october(&g_fixture));
    aggregate.flags = BANKBOOK_LINE_AGGREGATE;
    aggregate.rows = 12;
    aggregate.kind = BANKBOOK_KIND_CARD_SETTLEMENT;
    CHECK_EQ_U64(test, put(&aggregate), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_line_by_ref(&g_book, 1, aggregate.bank_ref, true), 4);
    CHECK_EQ_U64(test, bankbook_line_by_ref(&g_book, 1, aggregate.bank_ref, false), 1);
    CHECK_EQ_U64(test, bankbook_line_by_ref(&g_book, 2, aggregate.bank_ref, false), 0);
}

static void t_a_nightly_aggregate_keeps_its_night_within_seven_days(ctest_t *test) {
    bankbook_line_t night = bbfx_line(1, bbfx_day("2026-10-12"), 31000, 40);
    CHECK(test, bbfx_october(&g_fixture));
    night.flags = BANKBOOK_LINE_AGGREGATE;
    night.rows = 30;
    night.value_day = bbfx_day("2026-10-04");
    CHECK_EQ_U64(test, put(&night), BANKBOOK_REJECT_BAD_DATE);
    night.value_day = bbfx_day("2026-10-05");
    CHECK_EQ_U64(test, put(&night), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 4)->value_day, bbfx_day("2026-10-05"));
    night = bbfx_line(1, bbfx_day("2026-10-12"), 100, 41);
    night.value_day = bbfx_day("2026-10-20");
    CHECK_EQ_U64(test, put(&night), BANKBOOK_REJECT_BAD_DATE);
    night.value_day = BANKBOOK_DAY_MAX + 1;
    CHECK_EQ_U64(test, put(&night), BANKBOOK_REJECT_BAD_DATE);
}

static void t_bad_fields_are_refused(ctest_t *test) {
    bankbook_line_t line = fourth();
    CHECK(test, bbfx_october(&g_fixture));
    line.line = 9;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.kind = BANKBOOK_KINDS;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.flags = 8;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.rows = 0;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line.rows = 2;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.name_len = BANKBOOK_NAME_MAX + 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.reference_len = BANKBOOK_REFERENCE_MAX + 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.party_account_len = BANKBOOK_PARTY_ACCOUNT_MAX + 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    memset(line.bank_ref, 0, sizeof line.bank_ref);
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.seq = 0;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.void_reason = 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    line = fourth();
    line.reserved[12] = 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, g_book.n_lines, 3);
}

static void t_unknown_statements_bad_days_and_bad_amounts_are_refused(ctest_t *test) {
    bankbook_line_t line = fourth();
    CHECK(test, bbfx_october(&g_fixture));
    line.statement = 2;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_UNKNOWN);
    line = fourth();
    line.account = 2;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_UNKNOWN);
    line = fourth();
    line.booked_day = bbfx_day("2026-11-01");
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_DATE);
    line = fourth();
    line.amount_cents = 0;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_AMOUNT);
    line.amount_cents = -BANKBOOK_AMOUNT_MAX_CENTS - 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_AMOUNT);
    line.amount_cents = BANKBOOK_AMOUNT_MAX_CENTS;
    line.balance_cents = BANKBOOK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_BAD_AMOUNT);
    line.balance_cents = -BANKBOOK_BALANCE_MAX_CENTS;
    CHECK_EQ_U64(test, put(&line), BBFX_ACCEPTED);
}

static void t_a_line_on_a_day_the_account_was_not_active_is_refused(ctest_t *test) {
    bankbook_account_t shrunk;
    ev_t fact;
    bankbook_line_t line = fourth();
    CHECK(test, bbfx_october(&g_fixture));
    shrunk = *bankbook_account(&g_book, 1);
    shrunk.closed_day = bbfx_day("2026-10-21");
    fact = bbfx_ev(BANKBOOK_ACCOUNT_SET, &shrunk, sizeof shrunk);
    bankbook_fold(&g_book, &fact);
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_NOT_ACTIVE);
    line.booked_day = bbfx_day("2026-10-21");
    CHECK_EQ_U64(test, put(&line), BBFX_ACCEPTED);
}

static void t_a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing(ctest_t *test) {
    bankbook_line_t line = fourth();
    bankbook_line_t again = bbfx_line(1, bbfx_day("2026-10-10"), -4000, 2);
    ev_t out[BBFX_FACTS_CAP];
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, bbfx_close_month(&g_fixture, bbfx_day("2026-10-01")));
    CHECK_EQ_U64(test, bbfx_run(&g_fixture, BANKBOOK_PUT_LINE, &line, sizeof line, out), 1);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).reason, BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).day, bbfx_day("2026-10-25"));
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).id, 0);
    again.seq = 2;
    CHECK_EQ_U64(test, put(&again), BBFX_NOTHING);
    CHECK(test, bbfx_reopen_month(&g_fixture, bbfx_day("2026-10-01")));
    CHECK_EQ_U64(test, put(&line), BBFX_ACCEPTED);
}

static void t_a_line_into_a_voided_statement_is_refused(ctest_t *test) {
    bankbook_line_t line = fourth();
    bankbook_void_t decision = bbfx_void(BANKBOOK_VOID_STATEMENT, 1, BANKBOOK_VOID_WRONG_IMPORT);
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, bbfx_put_void(&g_fixture, &decision), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_VOIDED);
}

CTEST_SUITE("bankbook_line",
    {"a_new_line_gets_the_next_id", t_a_new_line_gets_the_next_id},
    {"an_equal_line_from_an_overlapping_statement_makes_nothing",
     t_an_equal_line_from_an_overlapping_statement_makes_nothing},
    {"an_aggregate_and_a_single_line_with_one_ref_are_two_lines",
     t_an_aggregate_and_a_single_line_with_one_ref_are_two_lines},
    {"a_nightly_aggregate_keeps_its_night_within_seven_days", t_a_nightly_aggregate_keeps_its_night_within_seven_days},
    {"bad_fields_are_refused", t_bad_fields_are_refused},
    {"unknown_statements_bad_days_and_bad_amounts_are_refused",
     t_unknown_statements_bad_days_and_bad_amounts_are_refused},
    {"a_line_on_a_day_the_account_was_not_active_is_refused",
     t_a_line_on_a_day_the_account_was_not_active_is_refused},
    {"a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing",
     t_a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing},
    {"a_line_into_a_voided_statement_is_refused", t_a_line_into_a_voided_statement_is_refused})
