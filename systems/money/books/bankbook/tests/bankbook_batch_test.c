#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum { BATCH_FULL = BOOKS_SUBMIT_LINES_MAX };

static books_line_put lines[BATCH_FULL];
static bench_batch batch;
static bench_record record;
static bench_record fact;

static bool october(void) {
    return bankbook_bench_open() && bench_october();
}

static void make_lines(uint32_t count, uint32_t first_seed) {
    for (uint32_t index = 0; index < count; index++) {
        bench_line(&lines[index], bench_day("2026-10-11") + (int32_t)(index % 20u), 100 + (int64_t)index,
                                  first_seed + index);
        lines[index].seq = (uint16_t)(index + 1u);
    }
}

static void t_a_mixed_batch_answers_each_line_in_order(ctest_t *test) {
    CHECK(test, october());
    make_lines(4, 100);
    lines[1].amount_cents = 0;
    bench_line(&lines[2], bench_day("2026-10-10"), -4000, 2);
    lines[2].seq = 2;
    CHECK_EQ_U64(test, bench_put_lines(1, lines, 4), BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, bankbook_bench_result(0).outcome, BOOKS_LINE_RECORDED);
    CHECK_EQ_U64(test, bankbook_bench_result(0).line, 4);
    CHECK_EQ_U64(test, bankbook_bench_result(1).outcome, BOOKS_LINE_REFUSED);
    CHECK_EQ_U64(test, bankbook_bench_result(1).reason, BOOKS_BANKBOOK_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(test, bankbook_bench_result(1).line, 0);
    CHECK_EQ_U64(test, bankbook_bench_result(2).outcome, BOOKS_LINE_HELD);
    CHECK_EQ_U64(test, bankbook_bench_result(2).line, 2);
    CHECK_EQ_U64(test, bankbook_bench_result(3).outcome, BOOKS_LINE_RECORDED);
    CHECK_EQ_U64(test, bankbook_bench_result(3).line, 5);
    CHECK_EQ_I64(test, bankbook_bench_result(3).amount_cents, 103);
    CHECK_EQ_U64(test, bankbook_bench_result(3).booked_day, bench_day("2026-10-14"));
    CHECK_EQ_U64(test, bankbook_bench_count_of(BOOKS_BANKBOOK_LINE_SET), 2);
    CHECK_EQ_U64(test, bankbook_bench_count_of(BOOKS_BANKBOOK_REJECTED), 1);
    CHECK_EQ_U64(test, bench_book()->n_lines, 5);
    CHECK_EQ_U64(test, bench_batch_answer().statement, 1);
    CHECK_EQ_U64(test, bench_batch_answer().line_count, 4);
}

static void t_a_ref_twice_in_one_batch_is_held_by_the_first(ctest_t *test) {
    CHECK(test, october());
    make_lines(3, 200);
    lines[2] = lines[0];
    CHECK_EQ_U64(test, bench_put_lines(1, lines, 3), BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, bankbook_bench_result(2).outcome, BOOKS_LINE_HELD);
    CHECK_EQ_U64(test, bankbook_bench_result(2).line, 4);
    make_lines(1, 300);
    lines[1] = lines[0];
    lines[1].amount_cents = 7;
    CHECK_EQ_U64(test, bench_put_lines(1, lines, 2), BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, bankbook_bench_result(1).outcome, BOOKS_LINE_REFUSED);
    CHECK_EQ_U64(test, bankbook_bench_result(1).reason, BOOKS_BANKBOOK_REJECT_CHANGED);
    CHECK_EQ_U64(test, bench_book()->n_lines, 6);
}

static void t_a_batch_of_fifty_lines_is_recorded_in_one_step(ctest_t *test) {
    CHECK(test, october());
    make_lines(BATCH_FULL, 1000);
    for (uint32_t index = 0; index < BATCH_FULL; index++) {
        bench_texts(&lines[index], "Seller of ice and cups", "Order 7781 for the summer bar",
                    "XX99TEST0000444455556666");
    }
    CHECK_EQ_U64(test, bench_put_lines(1, lines, BATCH_FULL), BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, bankbook_bench_count_of(BOOKS_BANKBOOK_LINE_SET), BATCH_FULL);
    CHECK_EQ_U64(test, bench_book()->n_lines, 3 + BATCH_FULL);
    CHECK_EQ_U64(test, bankbook_bench_result(BATCH_FULL - 1).line, 3 + BATCH_FULL);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 3 + BATCH_FULL, BOOKS_TEXT_PARTY_ACCOUNT).len, 24);
    CHECK_EQ_U64(test, bench_book()->pool_used, BATCH_FULL * (22u + 29u + 24u));
}

static void t_a_bad_text_is_stopped_but_its_line_is_recorded(ctest_t *test) {
    books_bankbook_line_set made;
    CHECK(test, october());
    make_lines(1, 400);
    bench_texts(&lines[0], "Seller", "Invoice\t4410", "XX99test0000444455556666");
    CHECK_EQ_U64(test, bench_put_line(1, &lines[0]), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_bench_result(0).stopped_field, BOOKS_TEXT_REFERENCE);
    CHECK_EQ_U64(test, bankbook_bench_result(0).stopped_reason, BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bankbook_bench_rejected().subject, 4);
    CHECK_EQ_U64(test, bankbook_bench_rejected().field, BOOKS_TEXT_REFERENCE);
    made = bench_line_set(0, &fact);
    CHECK_EQ_U64(test, made.text_missing, BOOKS_MISSING_REFERENCE | BOOKS_MISSING_PARTY_ACCOUNT);
    CHECK_EQ_U64(test, made.name_len, 6);
    CHECK_EQ_U64(test, made.reference_len, 0);
    CHECK_EQ_U64(test, fact.length, sizeof made + 6u);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 4, BOOKS_TEXT_NAME).len, 6);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 4, BOOKS_TEXT_REFERENCE).len, 0);
}

static void t_a_party_account_with_small_letters_is_stopped(ctest_t *test) {
    CHECK(test, october());
    make_lines(1, 450);
    bench_texts(&lines[0], "Seller", "Order 7781", "XX99test0000444455556666");
    CHECK_EQ_U64(test, bench_put_line(1, &lines[0]), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_bench_result(0).stopped_field, BOOKS_TEXT_PARTY_ACCOUNT);
    CHECK_EQ_U64(test, bankbook_bench_rejected().field, BOOKS_TEXT_PARTY_ACCOUNT);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->text_missing, BOOKS_MISSING_PARTY_ACCOUNT);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 4, BOOKS_TEXT_REFERENCE).len, 10);
}

static void t_a_text_that_is_not_utf8_is_left_missing_quietly(ctest_t *test) {
    books_bankbook_line_set made;
    CHECK(test, october());
    make_lines(1, 500);
    bench_texts(&lines[0], "Seller", "Order", NULL);
    lines[0].name[2] = (char)0xC3;
    CHECK_EQ_U64(test, bench_put_line(1, &lines[0]), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_bench_result(0).stopped_field, 0);
    CHECK_EQ_U64(test, bankbook_bench_count_of(BOOKS_BANKBOOK_REJECTED), 0);
    made = bench_line_set(0, &fact);
    CHECK_EQ_U64(test, made.text_missing, BOOKS_MISSING_NAME);
    CHECK_EQ_U64(test, made.reference_len, 5);
    CHECK_EQ_U64(test, bench_put_line(1, &lines[0]), BENCH_NOTHING);
}

static void send_batch(uint16_t statement, uint8_t count, uint32_t cut) {
    memset(&batch, 0, sizeof batch);
    batch.head.call = bankbook_bench_call();
    batch.head.statement = statement;
    batch.head.account = 1;
    batch.head.line_count = count;
    memcpy(batch.lines, lines, sizeof batch.lines);
    bench_batch_record(&batch, &record);
    record.length -= cut;
    (void)bankbook_bench_send(&record);
}

static void t_a_batch_that_does_not_hold_is_dropped(ctest_t *test) {
    CHECK(test, october());
    make_lines(BATCH_FULL, 600);
    send_batch(1, 0, 0);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    send_batch(0, 1, 0);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    send_batch(BOOKS_STATEMENTS_MAX + 1, 1, 0);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    send_batch(1, 2, 1);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    batch.head.line_count = BATCH_FULL + 1;
    bench_batch_record(&batch, &record);
    record.length += sizeof batch.lines[0];
    (void)bankbook_bench_send(&record);
    CHECK_EQ_U64(test, bankbook_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
}

static void t_a_batch_wholly_refused_answers_refused(ctest_t *test) {
    CHECK(test, october());
    make_lines(2, 700);
    CHECK_EQ_U64(test, bench_put_lines(9, lines, 2), BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bankbook_bench_result(0).reason, BOOKS_BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bankbook_bench_result(1).reason, BOOKS_BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bankbook_bench_count_of(BOOKS_BANKBOOK_REJECTED), 2);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 2);
    CHECK(test, bankbook_bench_direct() || bankbook_bench_caused_by_the_request());
}

CTEST_SUITE("bankbook_batch",
    {"a_mixed_batch_answers_each_line_in_order", t_a_mixed_batch_answers_each_line_in_order},
    {"a_ref_twice_in_one_batch_is_held_by_the_first", t_a_ref_twice_in_one_batch_is_held_by_the_first},
    {"a_batch_of_fifty_lines_is_recorded_in_one_step", t_a_batch_of_fifty_lines_is_recorded_in_one_step},
    {"a_bad_text_is_stopped_but_its_line_is_recorded", t_a_bad_text_is_stopped_but_its_line_is_recorded},
    {"a_party_account_with_small_letters_is_stopped", t_a_party_account_with_small_letters_is_stopped},
    {"a_text_that_is_not_utf8_is_left_missing_quietly", t_a_text_that_is_not_utf8_is_left_missing_quietly},
    {"a_batch_that_does_not_hold_is_dropped", t_a_batch_that_does_not_hold_is_dropped},
    {"a_batch_wholly_refused_answers_refused", t_a_batch_wholly_refused_answers_refused})
