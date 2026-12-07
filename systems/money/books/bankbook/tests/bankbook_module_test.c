#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_direct.h"

static direct_sink sink;
static bench_record record;

static void t_the_module_handles_three_requests_and_reads_its_book(ctest_t *test) {
    CHECK(test, strcmp(bankbook_module.name, "books.bankbook") == 0);
    CHECK_EQ_U64(test, bankbook_module.handler_count, 3);
    CHECK_EQ_U64(test, bankbook_module.handlers[0].kind, BOOKS_SET_ACCOUNT);
    CHECK_EQ_U64(test, bankbook_module.handlers[1].kind, BOOKS_SUBMIT_STATEMENT);
    CHECK_EQ_U64(test, bankbook_module.handlers[2].kind, BOOKS_SUBMIT_LINES);
    CHECK_EQ_U64(test, bankbook_module.handlers[2].emits[0].most, BOOKS_SUBMIT_LINES_MAX);
    CHECK_EQ_U64(test, bankbook_module.read_count, 1);
    CHECK(test, strcmp(bankbook_module.reads[0].selector, "books.book") == 0);
    CHECK_EQ_U64(test, bankbook_module.reads[0].bytes, sizeof(bankbook_book));
    CHECK_EQ_U64(test, bankbook_module.selector_count, 1);
    CHECK_EQ_U64(test, bankbook_module.selectors[0].fold_count, 8);
    CHECK_EQ_U64(test, bankbook_module.selectors[0].folds[6].kind, BOOKS_MONTHEND_CLOSED);
    CHECK_EQ_U64(test, bankbook_module.selectors[0].folds[7].kind, BOOKS_MONTHEND_REOPENED);
    CHECK_EQ_U64(test, bankbook_module.state_bytes, sizeof(bankbook_state));
    CHECK(test, bankbook_module.scratch_bytes >= sizeof(books_line_put) + BOOKS_SUBMIT_LINES_MAX * 96u);
}

static void t_the_book_and_the_reports_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(bankbook_book), 2558048);
    CHECK_EQ_U64(test, offsetof(bankbook_book, pool), 1508480);
    CHECK_EQ_U64(test, offsetof(bankbook_book, closed_months), 2557056);
    CHECK_EQ_U64(test, sizeof(bankbook_line), 88);
    CHECK_EQ_U64(test, sizeof(bankbook_coverage), 48);
    CHECK_EQ_U64(test, sizeof(bankbook_space), 32);
    CHECK_EQ_U64(test, BANKBOOK_POOL_BYTES, 1048576);
    CHECK_EQ_U64(test, BANKBOOK_CLOSED_MONTHS, 240);
    CHECK_EQ_I64(test, BANKBOOK_BALANCE_MAX_CENTS, 10000000000);
}

static void t_the_module_opens_in_the_bench_with_its_book(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, bankbook_bench_open());
    CHECK(test, evtest_state(&bankbook_bench_kit()->bench, "books.book", &bytes) == bench_book());
    CHECK_EQ_U64(test, bytes, sizeof(bankbook_book));
    CHECK_EQ_U64(test, bench_book()->n_accounts, 0);
}

static void t_a_request_without_its_book_answers_broken(ctest_t *test) {
    books_set_account account = bench_account("main-bank", BENCH_EUR, bench_day("2026-01-01"));
    books_submit_statement statement = bench_statement(1, bench_day("2026-10-01"), bench_day("2026-10-31"), (bench_balance){0, 0});
    books_answered answered;
    bench_account_record(&account, &record);
    direct_handle_blind(&record, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    memcpy(&answered, sink.record[0].bytes, sizeof answered);
    CHECK_EQ_U64(test, sink.record[0].kind, BOOKS_ANSWERED_LINES);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_BROKEN);
    bench_statement_record(&statement, &record);
    direct_handle_blind(&record, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    memcpy(&answered, sink.record[0].bytes, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_BROKEN);
}

static void t_lines_without_book_or_scratch_answer_broken(ctest_t *test) {
    static bench_batch batch;
    books_answered_batch answered;
    books_line_result result;
    memset(&batch, 0, sizeof batch);
    batch.head.call = bankbook_bench_call();
    batch.head.statement = 1;
    batch.head.line_count = 2;
    bench_line(&batch.lines[0], bench_day("2026-10-03"), 100, 1);
    bench_line(&batch.lines[1], bench_day("2026-10-04"), 100, 2);
    bench_batch_record(&batch, &record);
    direct_handle_blind(&record, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, sink.record[0].kind, BOOKS_ANSWERED_BATCH);
    CHECK_EQ_U64(test, sink.record[0].length, sizeof answered + 2u * sizeof result);
    memcpy(&answered, sink.record[0].bytes, sizeof answered);
    memcpy(&result, sink.record[0].bytes + sizeof answered + sizeof result, sizeof result);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answered.line_count, 2);
    CHECK_EQ_U64(test, result.outcome, BOOKS_LINE_REFUSED);
}

static void t_kit_and_direct_runs_give_the_same_book(ctest_t *test) {
    static bankbook_book kit_book;
    CHECK(test, bankbook_bench_open());
    CHECK(test, bench_october());
    memcpy(&kit_book, bench_book(), sizeof kit_book);
    CHECK(test, bankbook_bench_open_direct());
    CHECK(test, bench_october());
    CHECK(test, memcmp(&kit_book, bench_book(), sizeof kit_book) == 0);
}

CTEST_SUITE("bankbook_module",
    {"the_module_handles_three_requests_and_reads_its_book", t_the_module_handles_three_requests_and_reads_its_book},
    {"the_book_and_the_reports_are_pinned", t_the_book_and_the_reports_are_pinned},
    {"the_module_opens_in_the_bench_with_its_book", t_the_module_opens_in_the_bench_with_its_book},
    {"a_request_without_its_book_answers_broken", t_a_request_without_its_book_answers_broken},
    {"lines_without_book_or_scratch_answer_broken", t_lines_without_book_or_scratch_answer_broken},
    {"kit_and_direct_runs_give_the_same_book", t_kit_and_direct_runs_give_the_same_book})
