#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static uint8_t put(const bankbook_void_t *decision) {
    return bbfx_put_void(&g_fixture, decision);
}

static bool duplicate_line_added(void) {
    bankbook_line_t duplicate = bbfx_line(1, bbfx_day("2026-10-10"), -4000, 22);
    duplicate.seq = 4;
    return bbfx_put_line(&g_fixture, &duplicate) == BBFX_ACCEPTED;
}

static void t_a_voided_line_counts_nowhere_but_stays_listed(ctest_t *test) {
    bankbook_void_t decision = bbfx_void(BANKBOOK_VOID_LINE, 4, BANKBOOK_VOID_DUPLICATE);
    uint32_t lines = 0, listed[8];
    int64_t sum = 0;
    size_t matched = 0;
    CHECK(test, bbfx_october(&g_fixture));
    CHECK(test, duplicate_line_added());
    CHECK(test, !bankbook_statement_done(&g_book, 1, &lines, &sum));
    CHECK_EQ_U64(test, lines, 4);
    CHECK_EQ_U64(test, put(&decision), BBFX_ACCEPTED);
    CHECK(test, bankbook_statement_done(&g_book, 1, &lines, &sum));
    CHECK_EQ_U64(test, lines, 3);
    CHECK_EQ_I64(test, sum, 22500);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 4)->void_reason, BANKBOOK_VOID_DUPLICATE);
    CHECK_EQ_U64(test, bankbook_lines_between(&g_book, 1, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 0, listed,
                                              8, &matched),
                 4);
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_VOIDED);
}

static void t_a_voided_statement_voids_its_lines_and_covers_nothing(ctest_t *test) {
    bankbook_void_t decision = bbfx_void(BANKBOOK_VOID_STATEMENT, 1, BANKBOOK_VOID_WRONG_IMPORT);
    bankbook_void_t line_after = bbfx_void(BANKBOOK_VOID_LINE, 2, BANKBOOK_VOID_OTHER);
    bankbook_coverage_t coverage;
    uint32_t lines = 0;
    int64_t sum = 0;
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&line_after), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put(&decision), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, 1)->void_reason, BANKBOOK_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 1)->void_reason, BANKBOOK_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 2)->void_reason, BANKBOOK_VOID_OTHER);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 3)->void_reason, BANKBOOK_VOID_WRONG_IMPORT);
    CHECK(test, !bankbook_statement_done(&g_book, 1, &lines, &sum));
    CHECK_EQ_U64(test, lines, 0);
    CHECK(test, bankbook_coverage(&g_book, 1, bbfx_day("2026-10-15"), &coverage));
    CHECK_EQ_U64(test, coverage.covered_days, 0);
    CHECK_EQ_U64(test, coverage.first_gap_day, bbfx_day("2026-10-01"));
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_VOIDED);
    CHECK_EQ_U64(test, put(&line_after), BANKBOOK_REJECT_VOIDED);
}

static void t_a_void_in_a_closed_month_is_refused(ctest_t *test) {
    bankbook_void_t line = bbfx_void(BANKBOOK_VOID_LINE, 3, BANKBOOK_VOID_DUPLICATE);
    bankbook_void_t statement = bbfx_void(BANKBOOK_VOID_STATEMENT, 2, BANKBOOK_VOID_DUPLICATE);
    bankbook_statement_t spanning = bbfx_statement(1, bbfx_day("2026-10-28"), bbfx_day("2026-11-03"), 1, 1);
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &spanning), BBFX_ACCEPTED);
    CHECK(test, bbfx_close_month(&g_fixture, bbfx_day("2026-11-01")));
    CHECK_EQ_U64(test, put(&statement), BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, put(&line), BBFX_ACCEPTED);
    CHECK(test, bbfx_close_month(&g_fixture, bbfx_day("2026-10-01")));
    line.id = 2;
    CHECK_EQ_U64(test, put(&line), BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, bankbook_line(&g_book, 2)->void_reason, 0);
}

static void t_bad_fields_and_unknown_ids_are_refused(ctest_t *test) {
    bankbook_void_t decision = bbfx_void(3, 1, BANKBOOK_VOID_DUPLICATE);
    ev_t out[BBFX_FACTS_CAP];
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_BAD_FIELD);
    decision = bbfx_void(BANKBOOK_VOID_LINE, 1, 4);
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_BAD_FIELD);
    decision = bbfx_void(BANKBOOK_VOID_LINE, 1, BANKBOOK_VOID_DUPLICATE);
    decision.person = 0;
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_BAD_FIELD);
    decision = bbfx_void(BANKBOOK_VOID_LINE, 1, BANKBOOK_VOID_DUPLICATE);
    decision.decided_utc = 0;
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_BAD_FIELD);
    decision = bbfx_void(BANKBOOK_VOID_LINE, 1, BANKBOOK_VOID_DUPLICATE);
    decision.reserved2 = 1;
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_BAD_FIELD);
    decision = bbfx_void(BANKBOOK_VOID_STATEMENT, 70000, BANKBOOK_VOID_DUPLICATE);
    CHECK_EQ_U64(test, put(&decision), BANKBOOK_REJECT_UNKNOWN);
    decision = bbfx_void(BANKBOOK_VOID_LINE, 9, BANKBOOK_VOID_DUPLICATE);
    CHECK_EQ_U64(test, bbfx_run(&g_fixture, BANKBOOK_VOID, &decision, sizeof decision, out), 1);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).reason, BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).id, 9);
    CHECK_EQ_U64(test, g_book.n_rejected, 7);
}

CTEST_SUITE("bankbook_void",
    {"a_voided_line_counts_nowhere_but_stays_listed", t_a_voided_line_counts_nowhere_but_stays_listed},
    {"a_voided_statement_voids_its_lines_and_covers_nothing",
     t_a_voided_statement_voids_its_lines_and_covers_nothing},
    {"a_void_in_a_closed_month_is_refused", t_a_void_in_a_closed_month_is_refused},
    {"bad_fields_and_unknown_ids_are_refused", t_bad_fields_and_unknown_ids_are_refused})
