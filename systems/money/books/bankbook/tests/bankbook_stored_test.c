#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static bankbook_book image;
static bankbook_book before;
static bench_record record;

static bool stored(void (*change)(bankbook_book *)) {
    if (!bankbook_bench_open_direct() || !bench_october()) return false;
    memcpy(&image, bench_book(), sizeof image);
    change(&image);
    if (!bankbook_bench_open()) return false;
    memcpy(bankbook_bench_image(), &image, sizeof image);
    return bankbook_bench_preset_image();
}

static void counts_past_the_arrays(bankbook_book *book) {
    book->n_accounts = UINT32_MAX;
    book->n_statements = UINT32_MAX;
    book->n_lines = UINT32_MAX;
    book->pool_used = UINT32_MAX;
    book->n_closed = UINT32_MAX;
    book->n_rejected = UINT32_MAX;
    book->n_refused = UINT32_MAX;
}

static void pool_past_the_limit(bankbook_book *book) {
    book->pool_used = BANKBOOK_POOL_BYTES + 1u;
}

static void extremes(bankbook_book *book) {
    book->accounts[0].opened_day = INT32_MIN;
    book->accounts[0].closed_day = INT32_MAX;
    book->statements[0].opening_cents = INT64_MAX;
    book->statements[0].closing_cents = INT64_MIN;
    book->statements[0].from_day = INT32_MIN;
    book->statements[0].to_day = INT32_MAX;
    book->lines[0].line.amount_cents = INT64_MAX;
    book->lines[1].line.amount_cents = INT64_MAX;
    book->lines[2].line.booked_day = INT32_MIN;
    book->lines[0].text_at[0] = UINT32_MAX;
    book->lines[0].line.name_len = UINT8_MAX;
    book->closed_months[0] = INT32_MIN;
    book->n_closed = 1;
}

static bool fold_fact(uint16_t kind, const void *payload, uint32_t length) {
    record.kind = kind;
    record.length = length;
    memcpy(record.bytes, payload, length);
    return bankbook_bench_fold(&record, true) == EVTEST_OK;
}

static uint32_t fold_outside(books_bankbook_account_set *account, books_bankbook_statement_set *statement,
                             books_bankbook_line_set *line) {
    books_monthend_closed closed = {.month_day = bench_day("2026-11-01")};
    uint32_t folded = 0;
    account->account = BOOKS_ACCOUNTS_MAX + 1u;
    statement->statement = BOOKS_STATEMENTS_MAX + 1u;
    line->line = BOOKS_LINES_MAX + 1u;
    folded += fold_fact(BOOKS_BANKBOOK_ACCOUNT_SET, account, sizeof *account) ? 1u : 0u;
    folded += fold_fact(BOOKS_BANKBOOK_STATEMENT_SET, statement, sizeof *statement) ? 1u : 0u;
    folded += bench_fold_line(line, NULL) ? 1u : 0u;
    folded += bench_fold_text(BOOKS_LINES_MAX, BOOKS_TEXT_NAME, "Somebody") ? 1u : 0u;
    folded += fold_fact(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed) ? 1u : 0u;
    return folded + (bench_reopen_month(bench_day("2026-12-01")) ? 1u : 0u);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    books_bankbook_account_set account;
    books_bankbook_statement_set statement;
    books_bankbook_line_set line;
    CHECK(test, bankbook_bench_open_direct());
    CHECK(test, bench_october());
    account = *bankbook_account(bench_book(), 1);
    statement = *bankbook_statement(bench_book(), 1);
    line = *bankbook_line_of(bench_book(), 1);
    CHECK(test, stored(counts_past_the_arrays));
    memcpy(&before, bench_book(), sizeof before);
    CHECK_EQ_U64(test, fold_outside(&account, &statement, &line), 6);
    CHECK(test, memcmp(&before, bench_book(), sizeof before) == 0);
}

static void t_put_account_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    books_set_account extra = bench_account("extra-bank", BENCH_EUR, bench_day("2026-01-01"));
    CHECK(test, stored(counts_past_the_arrays));
    CHECK_EQ_U64(test, bench_put_account(&extra), BOOKS_BANKBOOK_REJECT_FULL);
}

static void t_put_statement_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    books_submit_statement extra = bench_statement(1, bench_day("2026-11-01"), bench_day("2026-11-30"), (bench_balance){0, 0});
    CHECK(test, stored(counts_past_the_arrays));
    CHECK_EQ_U64(test, bench_put_statement(&extra), BOOKS_BANKBOOK_REJECT_FULL);
}

static void t_put_line_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    static books_line_put extra;
    bench_line(&extra, bench_day("2026-10-15"), 100, 9);
    CHECK(test, stored(counts_past_the_arrays));
    CHECK_EQ_U64(test, bench_put_line(1, &extra), BOOKS_BANKBOOK_REJECT_FULL);
}

static void t_put_line_on_a_stored_pool_past_the_limit_is_refused(ctest_t *test) {
    static books_line_put extra;
    bench_line(&extra, bench_day("2026-10-15"), 100, 9);
    CHECK(test, stored(pool_past_the_limit));
    bench_texts(&extra, "Seller", NULL, NULL);
    CHECK_EQ_U64(test, bench_put_line(1, &extra), BOOKS_BANKBOOK_REJECT_TEXTS_FULL);
    bench_texts(&extra, NULL, NULL, NULL);
    CHECK_EQ_U64(test, bench_put_line(1, &extra), BENCH_ACCEPTED);
    CHECK(test, bench_fold_text(4, BOOKS_TEXT_NAME, "Seller"));
    CHECK_EQ_U64(test, bench_book()->pool_used, BANKBOOK_POOL_BYTES + 1u);
}

static void t_selectors_on_stored_counts_past_the_limits_stay_inside(ctest_t *test) {
    bankbook_coverage coverage;
    bankbook_space space;
    uint16_t statements[4];
    uint32_t lines[4];
    bankbook_range range = {.account = 1, .from_day = bench_day("2026-10-01"), .to_day = bench_day("2026-10-31")};
    bankbook_page page = {.skip = 0, .lines = lines, .cap = 4, .matched = 0};
    CHECK(test, stored(counts_past_the_arrays));
    CHECK(test, bankbook_space_of(bench_book(), &space));
    CHECK_EQ_U64(test, space.lines_free, 0);
    CHECK_EQ_U64(test, space.pool_free, 0);
    CHECK_EQ_U64(test, space.accounts_used, BOOKS_ACCOUNTS_MAX);
    CHECK_EQ_U64(test, bankbook_statements_of(bench_book(), &range, statements, 4), 1);
    CHECK_EQ_U64(test, bankbook_lines_between(bench_book(), &range, &page), 3);
    CHECK(test, bankbook_coverage_of(bench_book(), 1, range.from_day, &coverage));
    CHECK(test, bankbook_month_closed(bench_book(), range.from_day) == false);
    CHECK(test, bankbook_line_of(bench_book(), BOOKS_LINES_MAX) != NULL);
    CHECK(test, bankbook_line_of(bench_book(), BOOKS_LINES_MAX + 1u) == NULL);
}

static void t_stored_extremes_are_read_without_overflow(ctest_t *test) {
    bankbook_coverage coverage;
    uint32_t lines = 0;
    int64_t sum = 0, euro = 0;
    bankbook_voiding voiding = {.target = 1, .what = BOOKS_VOID_STATEMENT, .reason = 1, .person = BENCH_PERSON};
    static books_line_put extra;
    bench_line(&extra, bench_day("2026-10-15"), 100, 9);
    CHECK(test, stored(extremes));
    CHECK(test, !bankbook_statement_done(bench_book(), 1, &lines, &sum));
    CHECK(test, bankbook_coverage_of(bench_book(), 1, bench_day("2026-10-01"), &coverage));
    CHECK(test, bankbook_line_euro(bench_book(), 1, &euro));
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 1, BOOKS_TEXT_NAME).len, 0);
    CHECK_EQ_U64(test, bankbook_void_problem(bench_book(), &voiding), BANKBOOK_VALID);
    CHECK_EQ_U64(test, bench_put_line(1, &extra), BENCH_ACCEPTED);
    CHECK(test, !bankbook_month_closed(bench_book(), INT32_MIN));
    CHECK_EQ_U64(test, bankbook_first_closed_month(bench_book(), INT32_MIN, INT32_MAX), 0);
}

CTEST_SUITE("bankbook_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"put_account_on_a_stored_count_past_the_limit_is_refused", t_put_account_on_a_stored_count_past_the_limit_is_refused},
    {"put_statement_on_a_stored_count_past_the_limit_is_refused",
     t_put_statement_on_a_stored_count_past_the_limit_is_refused},
    {"put_line_on_a_stored_count_past_the_limit_is_refused", t_put_line_on_a_stored_count_past_the_limit_is_refused},
    {"put_line_on_a_stored_pool_past_the_limit_is_refused", t_put_line_on_a_stored_pool_past_the_limit_is_refused},
    {"selectors_on_stored_counts_past_the_limits_stay_inside",
     t_selectors_on_stored_counts_past_the_limits_stay_inside},
    {"stored_extremes_are_read_without_overflow", t_stored_extremes_are_read_without_overflow})
