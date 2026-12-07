#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static void fourth(books_line_put *line) {
    bench_line(line, bench_day("2026-10-25"), -1200, 4);
    line->seq = 4;
    line->balance_cents = 121300;
}

static uint8_t put(const books_line_put *line) {
    return bench_put_line(1, line);
}

static bool october(void) {
    return bankbook_bench_open() && bench_october();
}

static void t_a_new_line_gets_the_next_id(ctest_t *test) {
    static books_line_put line;
    fourth(&line);
    CHECK(test, october());
    CHECK_EQ_U64(test, put(&line), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_lines, 4);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->line, 4);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->balance_cents, 121300);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->account, 1);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->statement, 1);
    CHECK_EQ_U64(test, bankbook_line_by_ref(bench_book(), 1, line.bank_ref, false), 4);
    CHECK_EQ_U64(test, bankbook_bench_result(0).line, 4);
}

static void t_an_equal_line_from_an_overlapping_statement_makes_nothing(ctest_t *test) {
    books_submit_statement weekly =
        bench_statement(1, bench_day("2026-10-08"), bench_day("2026-10-14"), (bench_balance){125000, 121000});
    static books_line_put again;
    bench_line(&again, bench_day("2026-10-10"), -4000, 2);
    CHECK(test, october());
    weekly.n_lines = 1;
    CHECK_EQ_U64(test, bench_put_statement(&weekly), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_put_line(2, &again), BENCH_NOTHING);
    CHECK_EQ_U64(test, bankbook_bench_result(0).line, 2);
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
    again.amount_cents = -4001;
    CHECK_EQ_U64(test, bench_put_line(2, &again), BOOKS_BANKBOOK_REJECT_CHANGED);
    again.amount_cents = -4000;
    again.kind = BENCH_KIND_FEE;
    CHECK_EQ_U64(test, bench_put_line(2, &again), BOOKS_BANKBOOK_REJECT_CHANGED);
    again.kind = BENCH_KIND_OUT;
    bench_texts(&again, "Abc", NULL, NULL);
    CHECK_EQ_U64(test, bench_put_line(2, &again), BOOKS_BANKBOOK_REJECT_CHANGED);
}

static void t_an_aggregate_and_a_single_line_with_one_ref_are_two_lines(ctest_t *test) {
    static books_line_put aggregate;
    bench_line(&aggregate, bench_day("2026-10-03"), 25000, 1);
    CHECK(test, october());
    aggregate.flags = BOOKS_LINE_AGGREGATE;
    aggregate.rows = 12;
    aggregate.kind = 1;
    CHECK_EQ_U64(test, put(&aggregate), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_line_by_ref(bench_book(), 1, aggregate.bank_ref, true), 4);
    CHECK_EQ_U64(test, bankbook_line_by_ref(bench_book(), 1, aggregate.bank_ref, false), 1);
    CHECK_EQ_U64(test, bankbook_line_by_ref(bench_book(), 2, aggregate.bank_ref, false), 0);
}

static void t_a_nightly_aggregate_keeps_its_night_within_seven_days(ctest_t *test) {
    static books_line_put night;
    bench_line(&night, bench_day("2026-10-12"), 31000, 40);
    CHECK(test, october());
    night.flags = BOOKS_LINE_AGGREGATE;
    night.rows = 30;
    night.value_day = bench_day("2026-10-04");
    CHECK_EQ_U64(test, put(&night), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    night.value_day = bench_day("2026-10-05");
    CHECK_EQ_U64(test, put(&night), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->value_day, bench_day("2026-10-05"));
    bench_line(&night, bench_day("2026-10-12"), 100, 41);
    night.value_day = bench_day("2026-10-20");
    CHECK_EQ_U64(test, put(&night), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    night.value_day = BOOKS_DAY_MAX + 1;
    CHECK_EQ_U64(test, put(&night), BOOKS_BANKBOOK_REJECT_BAD_DATE);
}

static uint8_t put_broken(void (*spoil)(books_line_put *)) {
    static books_line_put line;
    fourth(&line);
    spoil(&line);
    return put(&line);
}

static void kind_past_the_list(books_line_put *line) {
    line->kind = BANKBOOK_KINDS;
}

static void flags_past_the_list(books_line_put *line) {
    line->flags = 8;
}

static void no_rows(books_line_put *line) {
    line->rows = 0;
}

static void rows_without_aggregate(books_line_put *line) {
    line->rows = 2;
}

static void name_too_long(books_line_put *line) {
    line->name_len = BOOKS_NAME_MAX + 1;
}

static void reference_too_long(books_line_put *line) {
    line->reference_len = BOOKS_REFERENCE_MAX + 1;
}

static void party_account_too_long(books_line_put *line) {
    line->party_account_len = BOOKS_PARTY_ACCOUNT_MAX + 1;
}

static void no_bank_ref(books_line_put *line) {
    memset(line->bank_ref, 0, sizeof line->bank_ref);
}

static void no_seq(books_line_put *line) {
    line->seq = 0;
}

static void reserved_byte(books_line_put *line) {
    line->reserved[4] = 1;
}

static void reserved_tail(books_line_put *line) {
    line->reserved2[5] = 1;
}

static void t_bad_fields_are_refused(ctest_t *test) {
    void (*const spoils[])(books_line_put *) = {
        kind_past_the_list, flags_past_the_list,    no_rows, rows_without_aggregate, name_too_long, reference_too_long,
        party_account_too_long, no_bank_ref, no_seq,
    };
    CHECK(test, october());
    for (size_t index = 0; index < sizeof spoils / sizeof spoils[0]; index++) {
        CHECK_EQ_U64(test, put_broken(spoils[index]), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
}

static void t_reserved_bytes_are_refused_by_the_wire_and_the_handler(ctest_t *test) {
    CHECK(test, october());
    CHECK_EQ_U64(test, put_broken(reserved_byte), BENCH_ODD);
    CHECK_EQ_U64(test, put_broken(reserved_tail), BENCH_ODD);
    CHECK(test, bankbook_bench_open_direct());
    CHECK(test, bench_october());
    CHECK_EQ_U64(test, put_broken(reserved_byte), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, put_broken(reserved_tail), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
}

static void t_unknown_statements_bad_days_and_bad_amounts_are_refused(ctest_t *test) {
    static books_line_put line;
    fourth(&line);
    CHECK(test, october());
    CHECK_EQ_U64(test, bench_put_line(2, &line), BOOKS_BANKBOOK_REJECT_UNKNOWN);
    line.booked_day = bench_day("2026-11-01");
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    fourth(&line);
    line.amount_cents = 0;
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_BAD_AMOUNT);
    line.amount_cents = -BOOKS_AMOUNT_MAX_CENTS - 1;
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_BAD_AMOUNT);
    line.amount_cents = BOOKS_AMOUNT_MAX_CENTS;
    line.balance_cents = BANKBOOK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_BAD_AMOUNT);
    line.balance_cents = -BANKBOOK_BALANCE_MAX_CENTS;
    CHECK_EQ_U64(test, put(&line), BENCH_ACCEPTED);
}

static void t_a_line_on_a_day_the_account_was_not_active_is_refused(ctest_t *test) {
    books_bankbook_account_set shrunk;
    static bench_record record;
    static books_line_put line;
    fourth(&line);
    CHECK(test, october());
    shrunk = *bankbook_account(bench_book(), 1);
    shrunk.closed_day = bench_day("2026-10-21");
    record.kind = BOOKS_BANKBOOK_ACCOUNT_SET;
    record.length = sizeof shrunk;
    memcpy(record.bytes, &shrunk, sizeof shrunk);
    CHECK_EQ_U64(test, bankbook_bench_fold(&record, true), EVTEST_OK);
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_NOT_ACTIVE);
    line.booked_day = bench_day("2026-10-21");
    CHECK_EQ_U64(test, put(&line), BENCH_ACCEPTED);
}

static void t_a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing(ctest_t *test) {
    static books_line_put line;
    static books_line_put again;
    fourth(&line);
    bench_line(&again, bench_day("2026-10-10"), -4000, 2);
    CHECK(test, october());
    CHECK(test, bankbook_bench_close_month(bench_day("2026-10-01")));
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_U64(test, bankbook_bench_rejected().day, bench_day("2026-10-25"));
    CHECK_EQ_U64(test, bankbook_bench_rejected().subject, 0);
    CHECK_EQ_U64(test, bankbook_bench_rejected().request, BOOKS_REQUEST_SUBMIT_LINES);
    CHECK_EQ_U64(test, bench_batch_answer().outcome, BOOKS_OUTCOME_REFUSED);
    again.seq = 2;
    CHECK_EQ_U64(test, put(&again), BENCH_NOTHING);
    CHECK_EQ_U64(test, bench_batch_answer().outcome, BOOKS_OUTCOME_UNCHANGED);
    CHECK(test, bench_reopen_month(bench_day("2026-10-01")));
    CHECK_EQ_U64(test, put(&line), BENCH_ACCEPTED);
}

static void t_a_line_into_a_voided_statement_is_refused(ctest_t *test) {
    static books_line_put line;
    fourth(&line);
    CHECK(test, october());
    CHECK_EQ_U64(test, bench_void(BOOKS_VOID_STATEMENT, 1, BOOKS_VOID_WRONG_IMPORT), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, put(&line), BOOKS_BANKBOOK_REJECT_VOIDED);
}

CTEST_SUITE("bankbook_line",
    {"a_new_line_gets_the_next_id", t_a_new_line_gets_the_next_id},
    {"an_equal_line_from_an_overlapping_statement_makes_nothing",
     t_an_equal_line_from_an_overlapping_statement_makes_nothing},
    {"an_aggregate_and_a_single_line_with_one_ref_are_two_lines",
     t_an_aggregate_and_a_single_line_with_one_ref_are_two_lines},
    {"a_nightly_aggregate_keeps_its_night_within_seven_days", t_a_nightly_aggregate_keeps_its_night_within_seven_days},
    {"bad_fields_are_refused", t_bad_fields_are_refused},
    {"reserved_bytes_are_refused_by_the_wire_and_the_handler",
     t_reserved_bytes_are_refused_by_the_wire_and_the_handler},
    {"unknown_statements_bad_days_and_bad_amounts_are_refused",
     t_unknown_statements_bad_days_and_bad_amounts_are_refused},
    {"a_line_on_a_day_the_account_was_not_active_is_refused",
     t_a_line_on_a_day_the_account_was_not_active_is_refused},
    {"a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing",
     t_a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing},
    {"a_line_into_a_voided_statement_is_refused", t_a_line_into_a_voided_statement_is_refused})
