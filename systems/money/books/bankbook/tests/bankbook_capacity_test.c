#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum {
    TEXTS_PER_LINE = BOOKS_NAME_MAX + BOOKS_REFERENCE_MAX + BOOKS_PARTY_ACCOUNT_MAX,
    REF_BASE = 1000,
    FILLER_BYTES = 320
};

static char filler[FILLER_BYTES];

static const char *filler_of(uint32_t length) {
    memset(filler, 'a', sizeof filler);
    filler[length < FILLER_BYTES ? length : FILLER_BYTES - 1u] = '\0';
    return filler;
}

static bool fold_line(uint32_t line_id, uint8_t name_len, uint8_t reference_len, uint8_t party_account_len) {
    books_bankbook_line_set line;
    memset(&line, 0, sizeof line);
    line.line = line_id;
    line.statement = 1;
    line.account = 1;
    line.kind = BENCH_KIND_IN;
    line.booked_day = bench_day("2026-10-15");
    line.amount_cents = 100;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    bench_ref(REF_BASE + line_id, line.bank_ref);
    line.rows = 1;
    line.seq = 1;
    line.name_len = name_len;
    line.reference_len = reference_len;
    line.party_account_len = party_account_len;
    return bench_fold_line(&line, filler_of((uint32_t)name_len + reference_len + party_account_len));
}

static bool fill_accounts(void) {
    char label[BOOKS_LABEL_MAX];
    if (!bankbook_bench_open_direct()) return false;
    for (uint32_t number = 0; number < BOOKS_ACCOUNTS_MAX; number++) {
        books_set_account account;
        memset(label, 0, sizeof label);
        memcpy(label, "bank-a", 6);
        label[5] = (char)('a' + number);
        account = bench_account(label, BENCH_EUR, bench_day("2026-01-01"));
        if (bench_put_account(&account) != BENCH_ACCEPTED) return false;
    }
    return bench_book()->n_accounts == BOOKS_ACCOUNTS_MAX;
}

static void t_the_17th_account_is_full_but_held_accounts_still_change(ctest_t *test) {
    static books_set_account extra;
    static books_set_account held;
    extra = bench_account("extra-bank", BENCH_EUR, bench_day("2026-01-01"));
    held = bankbook_bench_change(BOOKS_ACCOUNTS_MAX, BOOKS_ACCOUNT_GIVEN_CLOSED);
    CHECK(test, fill_accounts());
    CHECK_EQ_U64(test, bench_put_account(&extra), BOOKS_BANKBOOK_REJECT_FULL);
    held.closed_day = bench_day("2026-12-31");
    CHECK_EQ_U64(test, bench_put_account(&held), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_accounts, BOOKS_ACCOUNTS_MAX);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 1);
}

static bool fill_statements(void) {
    if (!bankbook_bench_open_direct() || !bench_october()) return false;
    for (uint32_t number = 1; number < BOOKS_STATEMENTS_MAX; number++) {
        books_submit_statement statement =
            bench_statement(2, bench_day("2026-10-01"), bench_day("2026-10-31"), (bench_balance){number, number});
        if (bench_put_statement(&statement) != BENCH_ACCEPTED) return false;
    }
    return bench_book()->n_statements == BOOKS_STATEMENTS_MAX;
}

static void t_the_1025th_statement_is_full_but_a_file_still_attaches(ctest_t *test) {
    books_submit_statement extra = bench_statement(2, bench_day("2026-11-01"), bench_day("2026-11-30"), (bench_balance){0, 0});
    books_submit_statement held = bench_statement(2, 0, 0, (bench_balance){0, 0});
    CHECK(test, fill_statements());
    CHECK_EQ_U64(test, bench_put_statement(&extra), BOOKS_BANKBOOK_REJECT_FULL);
    held.statement = BOOKS_STATEMENTS_MAX;
    CHECK_EQ_U64(test, bench_put_statement(&held), BENCH_NOTHING);
    held.file = 88;
    CHECK_EQ_U64(test, bench_put_statement(&held), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), BOOKS_STATEMENTS_MAX)->file, 88);
    CHECK_EQ_U64(test, bench_book()->n_statements, BOOKS_STATEMENTS_MAX);
}

static void t_the_16385th_line_is_full_but_a_reimport_makes_nothing(ctest_t *test) {
    static books_line_put extra;
    static books_line_put again;
    bankbook_space space;
    bool folded = true;
    bench_line(&extra, bench_day("2026-10-15"), 100, 9);
    bench_line(&again, bench_day("2026-10-15"), 100, REF_BASE + 500);
    CHECK(test, bankbook_bench_open_direct());
    CHECK(test, bench_october());
    for (uint32_t line_id = 4; line_id <= BOOKS_LINES_MAX; line_id++) folded = folded && fold_line(line_id, 0, 0, 0);
    CHECK(test, folded);
    CHECK_EQ_U64(test, bench_book()->n_lines, BOOKS_LINES_MAX);
    CHECK_EQ_U64(test, bench_put_line(1, &extra), BOOKS_BANKBOOK_REJECT_FULL);
    CHECK_EQ_U64(test, bench_put_line(1, &again), BENCH_NOTHING);
    CHECK_EQ_U64(test, bankbook_bench_result(0).line, 500);
    CHECK(test, fold_line(BOOKS_LINES_MAX + 1u, 0, 0, 0));
    CHECK_EQ_U64(test, bench_book()->n_lines, BOOKS_LINES_MAX);
    CHECK(test, bankbook_space_of(bench_book(), &space));
    CHECK_EQ_U64(test, space.lines_free, 0);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 2);
}

static void t_the_pool_refuses_a_line_whose_texts_do_not_fit(ctest_t *test) {
    static books_line_put big;
    static books_line_put small;
    uint32_t line_id = 4, left;
    bench_line(&big, bench_day("2026-10-15"), 100, 9);
    bench_line(&small, bench_day("2026-10-15"), 100, 10);
    CHECK(test, bankbook_bench_open_direct());
    CHECK(test, bench_october());
    while (BANKBOOK_POOL_BYTES - bench_book()->pool_used >= TEXTS_PER_LINE) {
        CHECK(test, fold_line(line_id++, BOOKS_NAME_MAX, BOOKS_REFERENCE_MAX, BOOKS_PARTY_ACCOUNT_MAX));
    }
    left = BANKBOOK_POOL_BYTES - bench_book()->pool_used;
    CHECK(test, left < TEXTS_PER_LINE && left > 1u && left <= BOOKS_NAME_MAX);
    bench_texts(&big, filler_of(left + 1u), NULL, NULL);
    CHECK_EQ_U64(test, bench_put_line(1, &big), BOOKS_BANKBOOK_REJECT_TEXTS_FULL);
    bench_texts(&big, filler_of(left - 1u), NULL, "1");
    CHECK_EQ_U64(test, bench_put_line(1, &big), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->pool_used, BANKBOOK_POOL_BYTES);
    bench_texts(&small, NULL, NULL, "1");
    CHECK_EQ_U64(test, bench_put_line(1, &small), BOOKS_BANKBOOK_REJECT_TEXTS_FULL);
    bench_texts(&small, NULL, NULL, NULL);
    CHECK_EQ_U64(test, bench_put_line(1, &small), BENCH_ACCEPTED);
}

CTEST_SUITE("bankbook_capacity",
    {"the_17th_account_is_full_but_held_accounts_still_change",
     t_the_17th_account_is_full_but_held_accounts_still_change},
    {"the_1025th_statement_is_full_but_a_file_still_attaches",
     t_the_1025th_statement_is_full_but_a_file_still_attaches},
    {"the_16385th_line_is_full_but_a_reimport_makes_nothing", t_the_16385th_line_is_full_but_a_reimport_makes_nothing},
    {"the_pool_refuses_a_line_whose_texts_do_not_fit", t_the_pool_refuses_a_line_whose_texts_do_not_fit})
