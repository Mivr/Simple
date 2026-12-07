#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static books_submit_statement november(void) {
    books_submit_statement statement =
        bench_statement(1, bench_day("2026-11-01"), bench_day("2026-11-30"), (bench_balance){122500, 130000});
    statement.n_lines = 4;
    statement.source = BOOKS_STATEMENT_FILE;
    statement.checksum[0] = 0xAB;
    statement.checksum[15] = 0xCD;
    return statement;
}

static uint8_t put(const books_submit_statement *statement) {
    return bench_put_statement(statement);
}

static bool october(void) {
    return bankbook_bench_open() && bench_october();
}

static void check_answered(ctest_t *test, uint64_t subject, uint64_t added) {
    books_answered answered = bankbook_bench_answered();
    CHECK_EQ_U64(test, answered.subject, subject);
    CHECK_EQ_U64(test, answered.added, added);
}

static uint64_t answered_subject(void) {
    books_answered answered = bankbook_bench_answered();
    return answered.subject;
}

static void t_a_new_statement_gets_the_next_id_and_a_retry_makes_nothing(ctest_t *test) {
    books_submit_statement statement = november();
    CHECK(test, october());
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_statements, 2);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->statement, 2);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->closing_cents, 130000);
    check_answered(test, 2, 1);
    statement.source = BOOKS_STATEMENT_TYPED;
    statement.file = 12;
    CHECK_EQ_U64(test, put(&statement), BENCH_NOTHING);
    CHECK_EQ_U64(test, answered_subject(), 2);
    CHECK_EQ_U64(test, bench_book()->n_statements, 2);
}

static void t_a_file_is_attached_also_in_a_closed_month(ctest_t *test) {
    books_submit_statement statement = november();
    CHECK(test, october());
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    CHECK(test, bankbook_bench_close_month(bench_day("2026-11-01")));
    statement.statement = 2;
    statement.file = 31;
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->file, 31);
    CHECK_EQ_U64(test, put(&statement), BENCH_NOTHING);
    statement.file = 32;
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->file, 32);
    CHECK_EQ_U64(test, bankbook_bench_answered().added, 0);
}

static void t_an_attach_keeps_every_held_field_but_the_file(ctest_t *test) {
    books_submit_statement statement = november();
    books_submit_statement attach;
    CHECK(test, october());
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    memset(&attach, 0, sizeof attach);
    attach.call = bankbook_bench_call();
    attach.statement = 2;
    attach.account = 9;
    attach.file = 40;
    attach.closing_cents = 1;
    CHECK_EQ_U64(test, put(&attach), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->file, 40);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->closing_cents, 130000);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->account, 1);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->checksum[15], 0xCD);
}

static void t_overlapping_statements_are_both_held(ctest_t *test) {
    books_submit_statement monthly = november();
    books_submit_statement weekly =
        bench_statement(1, bench_day("2026-11-02"), bench_day("2026-11-08"), (bench_balance){122500, 124000});
    CHECK(test, october());
    CHECK_EQ_U64(test, put(&monthly), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, put(&weekly), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_statements, 3);
}

static void t_bad_fields_and_unknown_ids_are_refused(ctest_t *test) {
    books_submit_statement statement = november();
    CHECK(test, october());
    statement.account = 0;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    statement = november();
    statement.source = 4;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    statement.source = 0;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    statement = november();
    statement.account = 3;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_UNKNOWN);
    statement = november();
    statement.statement = 5;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bankbook_bench_rejected().subject, 5);
    CHECK_EQ_U64(test, bench_book()->n_statements, 1);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 5);
}

static void t_bad_days_inactive_days_and_bad_balances_are_refused(ctest_t *test) {
    books_submit_statement statement = november();
    CHECK(test, october());
    statement.from_day = BOOKS_DAY_MIN - 1;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    statement = november();
    statement.to_day = statement.from_day - 1;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    statement = bench_statement(1, bench_day("2026-01-01"), bench_day("2027-02-05"), (bench_balance){0, 0});
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    statement.to_day--;
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    statement = bench_statement(1, bench_day("2025-12-31"), bench_day("2026-01-05"), (bench_balance){0, 0});
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_NOT_ACTIVE);
    CHECK_EQ_U64(test, bankbook_bench_answered().from_day, bench_day("2025-12-31"));
    statement = november();
    statement.opening_cents = BANKBOOK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_AMOUNT);
    statement.opening_cents = -BANKBOOK_BALANCE_MAX_CENTS;
    statement.closing_cents = BANKBOOK_NO_BALANCE;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_BAD_AMOUNT);
    statement.closing_cents = BANKBOOK_BALANCE_MAX_CENTS;
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
}

static void t_a_statement_touching_a_closed_month_is_refused(ctest_t *test) {
    books_submit_statement statement = bench_statement(1, bench_day("2026-09-25"), bench_day("2026-10-05"), (bench_balance){9, 9});
    CHECK(test, october());
    CHECK(test, bankbook_bench_close_month(bench_day("2026-09-01")));
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, bankbook_bench_rejected().day, bench_day("2026-09-25"));
    CHECK_EQ_U64(test, bankbook_bench_rejected().request, BOOKS_REQUEST_SUBMIT_STATEMENT);
    CHECK_EQ_U64(test, bankbook_bench_answered().from_day, bench_day("2026-09-01"));
    statement.from_day = bench_day("2026-10-01");
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    CHECK(test, bench_reopen_month(bench_day("2026-09-01")));
    statement.from_day = bench_day("2026-09-25");
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
}

static void t_a_retry_in_a_closed_month_makes_nothing(ctest_t *test) {
    books_submit_statement statement = november();
    CHECK(test, october());
    CHECK_EQ_U64(test, put(&statement), BENCH_ACCEPTED);
    CHECK(test, bankbook_bench_close_month(bench_day("2026-11-01")));
    CHECK_EQ_U64(test, put(&statement), BENCH_NOTHING);
    statement.n_lines++;
    CHECK_EQ_U64(test, put(&statement), BOOKS_BANKBOOK_REJECT_CLOSED);
}

static void t_a_request_of_a_bad_call_or_id_is_dropped(ctest_t *test) {
    books_submit_statement statement = november();
    static bench_record record;
    CHECK(test, october());
    statement.call.ticket.caller = 0;
    CHECK_EQ_U64(test, put(&statement), BENCH_ODD);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    statement = november();
    statement.statement = BOOKS_STATEMENTS_MAX + 1;
    CHECK_EQ_U64(test, put(&statement), BENCH_ODD);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    statement = november();
    statement.account = BOOKS_ACCOUNTS_MAX + 1;
    bench_statement_record(&statement, &record);
    CHECK_EQ_U64(test, bankbook_bench_send(&record), EVTEST_OK);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 0);
}

CTEST_SUITE("bankbook_statement",
    {"a_new_statement_gets_the_next_id_and_a_retry_makes_nothing",
     t_a_new_statement_gets_the_next_id_and_a_retry_makes_nothing},
    {"a_file_is_attached_also_in_a_closed_month", t_a_file_is_attached_also_in_a_closed_month},
    {"an_attach_keeps_every_held_field_but_the_file", t_an_attach_keeps_every_held_field_but_the_file},
    {"overlapping_statements_are_both_held", t_overlapping_statements_are_both_held},
    {"bad_fields_and_unknown_ids_are_refused", t_bad_fields_and_unknown_ids_are_refused},
    {"bad_days_inactive_days_and_bad_balances_are_refused", t_bad_days_inactive_days_and_bad_balances_are_refused},
    {"a_statement_touching_a_closed_month_is_refused", t_a_statement_touching_a_closed_month_is_refused},
    {"a_retry_in_a_closed_month_makes_nothing", t_a_retry_in_a_closed_month_makes_nothing},
    {"a_request_of_a_bad_call_or_id_is_dropped", t_a_request_of_a_bad_call_or_id_is_dropped})
