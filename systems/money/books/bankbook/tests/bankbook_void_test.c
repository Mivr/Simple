#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static bool october(void) {
    return bankbook_bench_open() && bench_october();
}

static bool duplicate_line_added(void) {
    static books_line_put duplicate;
    bench_line(&duplicate, bench_day("2026-10-10"), -4000, 22);
    duplicate.seq = 4;
    return bench_put_line(1, &duplicate) == BENCH_ACCEPTED;
}

static void t_a_voided_line_counts_nowhere_but_stays_listed(ctest_t *test) {
    uint32_t lines = 0, listed[8];
    int64_t sum = 0;
    bankbook_range october_days = {.account = 1, .from_day = bench_day("2026-10-01"), .to_day = bench_day("2026-10-31")};
    bankbook_page page = {.skip = 0, .lines = listed, .cap = 8, .matched = 0};
    CHECK(test, october());
    CHECK(test, duplicate_line_added());
    CHECK(test, !bankbook_statement_done(bench_book(), 1, &lines, &sum));
    CHECK_EQ_U64(test, lines, 4);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 4, BOOKS_VOID_DUPLICATE), BENCH_ACCEPTED);
    CHECK(test, bankbook_statement_done(bench_book(), 1, &lines, &sum));
    CHECK_EQ_U64(test, lines, 3);
    CHECK_EQ_I64(test, sum, 22500);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->void_reason, BOOKS_VOID_DUPLICATE);
    CHECK_EQ_U64(test, bankbook_lines_between(bench_book(), &october_days, &page), 4);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 4, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_VOIDED);
}

static void t_a_voided_statement_voids_its_lines_and_covers_nothing(ctest_t *test) {
    bankbook_coverage coverage;
    uint32_t lines = 0;
    int64_t sum = 0;
    CHECK(test, october());
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 2, BOOKS_VOID_OTHER), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_STATEMENT, 1, BOOKS_VOID_WRONG_IMPORT), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 1)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 1)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 2)->void_reason, BOOKS_VOID_OTHER);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 3)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK(test, !bankbook_statement_done(bench_book(), 1, &lines, &sum));
    CHECK_EQ_U64(test, lines, 0);
    CHECK(test, bankbook_coverage_of(bench_book(), 1, bench_day("2026-10-15"), &coverage));
    CHECK_EQ_U64(test, coverage.covered_days, 0);
    CHECK_EQ_U64(test, coverage.first_gap_day, bench_day("2026-10-01"));
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_STATEMENT, 1, BOOKS_VOID_WRONG_IMPORT), BOOKS_BANKBOOK_REJECT_VOIDED);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 2, BOOKS_VOID_OTHER), BOOKS_BANKBOOK_REJECT_VOIDED);
}

static void t_a_void_in_a_closed_month_is_refused(ctest_t *test) {
    books_submit_statement spanning = bench_statement(1, bench_day("2026-10-28"), bench_day("2026-11-03"), (bench_balance){1, 1});
    bankbook_voiding voiding = {.target = 2, .what = BOOKS_VOID_STATEMENT, .reason = 1, .person = BENCH_PERSON};
    CHECK(test, october());
    CHECK_EQ_U64(test, bench_put_statement(&spanning), BENCH_ACCEPTED);
    CHECK(test, bankbook_bench_close_month(bench_day("2026-11-01")));
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_STATEMENT, 2, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, bankbook_void_day(bench_book(), &voiding), bench_day("2026-11-01"));
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 3, BOOKS_VOID_DUPLICATE), BENCH_ACCEPTED);
    CHECK(test, bankbook_bench_close_month(bench_day("2026-10-01")));
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 2, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_CLOSED);
    voiding.what = BOOKS_VOID_LINE;
    CHECK_EQ_U64(test, bankbook_void_day(bench_book(), &voiding), bench_day("2026-10-10"));
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 2)->void_reason, 0);
}

static void t_bad_fields_and_unknown_ids_are_refused(ctest_t *test) {
    bankbook_voiding voiding = {.target = 1, .what = BOOKS_VOID_LINE, .reason = BOOKS_VOID_DUPLICATE, .person = 0};
    CHECK(test, october());
    CHECK_EQ_U64(test, bench_void(3, 1, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 1, 4), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 1, 0), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bankbook_void_problem(bench_book(), &voiding), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bankbook_void_problem(bench_book(), NULL), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bankbook_void_problem(NULL, &voiding), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bankbook_void_day(NULL, &voiding), 0);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_STATEMENT, 70000, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 9, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_LINE, 0, BOOKS_VOID_DUPLICATE), BOOKS_BANKBOOK_REJECT_UNKNOWN);
}

static void t_a_voided_fact_the_fold_cannot_place_changes_nothing(ctest_t *test) {
    static bankbook_book before;
    static bench_record record;
    books_bankbook_voided voided = {.target = 99, .what = BOOKS_VOID_LINE, .reason = 1, .person = BENCH_PERSON};
    CHECK(test, october());
    memcpy(&before, bench_book(), sizeof before);
    record.kind = BOOKS_BANKBOOK_VOIDED;
    record.length = sizeof voided;
    memcpy(record.bytes, &voided, sizeof voided);
    CHECK_EQ_U64(test, bankbook_bench_fold(&record, true), EVTEST_OK);
    voided.what = BOOKS_VOID_STATEMENT;
    memcpy(record.bytes, &voided, sizeof voided);
    CHECK_EQ_U64(test, bankbook_bench_fold(&record, true), EVTEST_OK);
    voided.what = 7;
    voided.target = 1;
    memcpy(record.bytes, &voided, sizeof voided);
    CHECK_EQ_U64(test, bankbook_bench_fold(&record, true), EVTEST_OK);
    CHECK(test, memcmp(&before, bench_book(), sizeof before) == 0);
}

static void t_a_file_still_attaches_to_a_voided_statement(ctest_t *test) {
    books_submit_statement attach = bench_statement(1, 0, 0, (bench_balance){0, 0});
    CHECK(test, october());
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_STATEMENT, 1, BOOKS_VOID_WRONG_IMPORT), BENCH_ACCEPTED);
    attach.statement = 1;
    attach.file = 7;
    CHECK_EQ_U64(test, bench_put_statement(&attach), BENCH_NOTHING);
    attach.file = 9;
    CHECK_EQ_U64(test, bench_put_statement(&attach), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 1)->file, 9);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 1)->void_reason, BOOKS_VOID_WRONG_IMPORT);
}

CTEST_SUITE("bankbook_void",
    {"a_voided_line_counts_nowhere_but_stays_listed", t_a_voided_line_counts_nowhere_but_stays_listed},
    {"a_voided_statement_voids_its_lines_and_covers_nothing",
     t_a_voided_statement_voids_its_lines_and_covers_nothing},
    {"a_void_in_a_closed_month_is_refused", t_a_void_in_a_closed_month_is_refused},
    {"bad_fields_and_unknown_ids_are_refused", t_bad_fields_and_unknown_ids_are_refused},
    {"a_voided_fact_the_fold_cannot_place_changes_nothing", t_a_voided_fact_the_fold_cannot_place_changes_nothing},
    {"a_file_still_attaches_to_a_voided_statement", t_a_file_still_attaches_to_a_voided_statement})
