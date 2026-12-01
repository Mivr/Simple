#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

enum { TEXTS_PER_LINE = BANKBOOK_NAME_MAX + BANKBOOK_REFERENCE_MAX + BANKBOOK_PARTY_ACCOUNT_MAX, REF_BASE = 1000 };

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static void fold_line(uint32_t line_id, uint8_t name_len, uint8_t reference_len, uint8_t party_account_len) {
    bankbook_line_t line = bbfx_line(1, bbfx_day("2026-10-15"), 100, REF_BASE + line_id);
    ev_t fact;
    line.line = line_id;
    line.name_len = name_len;
    line.reference_len = reference_len;
    line.party_account_len = party_account_len;
    fact = bbfx_ev(BANKBOOK_LINE_SET, &line, sizeof line);
    bankbook_fold(&g_book, &fact);
}

static bool fill_accounts(void) {
    char label[BANKBOOK_LABEL_MAX];
    uint32_t number;
    bbfx_reset(&g_fixture);
    for (number = 0; number < BANKBOOK_ACCOUNTS_CAP; number++) {
        bankbook_account_t account;
        memset(label, 0, sizeof label);
        memcpy(label, "bank-a", 6);
        label[5] = (char)('a' + number);
        account = bbfx_account(label, BBFX_EUR, bbfx_day("2026-01-01"));
        if (bbfx_put_account(&g_fixture, &account) != BBFX_ACCEPTED) return false;
    }
    return g_book.n_accounts == BANKBOOK_ACCOUNTS_CAP;
}

static void t_the_17th_account_is_full_but_held_accounts_still_change(ctest_t *test) {
    bankbook_account_t extra = bbfx_account("extra-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    bankbook_account_t held;
    CHECK(test, fill_accounts());
    CHECK_EQ_U64(test, bbfx_put_account(&g_fixture, &extra), BANKBOOK_REJECT_FULL);
    held = *bankbook_account(&g_book, 16);
    held.closed_day = bbfx_day("2026-12-31");
    CHECK_EQ_U64(test, bbfx_put_account(&g_fixture, &held), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, g_book.n_accounts, BANKBOOK_ACCOUNTS_CAP);
    CHECK_EQ_U64(test, g_book.n_rejected, 1);
}

static bool fill_statements(void) {
    uint32_t number;
    if (!bbfx_october(&g_fixture)) return false;
    for (number = 1; number < BANKBOOK_STATEMENTS_CAP; number++) {
        bankbook_statement_t statement =
            bbfx_statement(2, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), number, number);
        if (bbfx_put_statement(&g_fixture, &statement) != BBFX_ACCEPTED) return false;
    }
    return g_book.n_statements == BANKBOOK_STATEMENTS_CAP;
}

static void t_the_1025th_statement_is_full_but_a_file_still_attaches(ctest_t *test) {
    bankbook_statement_t extra = bbfx_statement(2, bbfx_day("2026-11-01"), bbfx_day("2026-11-30"), 0, 0);
    bankbook_statement_t held;
    CHECK(test, fill_statements());
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &extra), BANKBOOK_REJECT_FULL);
    held = *bankbook_statement(&g_book, BANKBOOK_STATEMENTS_CAP);
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &held), BBFX_NOTHING);
    held.file = 88;
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &held), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_statement(&g_book, BANKBOOK_STATEMENTS_CAP)->file, 88);
    CHECK_EQ_U64(test, g_book.n_statements, BANKBOOK_STATEMENTS_CAP);
}

static void t_the_16385th_line_is_full_but_a_reimport_makes_nothing(ctest_t *test) {
    bankbook_line_t extra = bbfx_line(1, bbfx_day("2026-10-15"), 100, 9);
    bankbook_line_t again = bbfx_line(1, bbfx_day("2026-10-15"), 100, REF_BASE + 500);
    bankbook_space_t space;
    uint32_t line_id;
    CHECK(test, bbfx_october(&g_fixture));
    for (line_id = 4; line_id <= BANKBOOK_LINES_CAP; line_id++) fold_line(line_id, 0, 0, 0);
    CHECK_EQ_U64(test, g_book.n_lines, BANKBOOK_LINES_CAP);
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &extra), BANKBOOK_REJECT_FULL);
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &again), BBFX_NOTHING);
    fold_line(BANKBOOK_LINES_CAP + 1u, 0, 0, 0);
    CHECK_EQ_U64(test, g_book.n_lines, BANKBOOK_LINES_CAP);
    CHECK(test, bankbook_space(&g_book, &space));
    CHECK_EQ_U64(test, space.lines_free, 0);
    CHECK_EQ_U64(test, g_book.n_rejected, 2);
}

static void t_the_pool_refuses_a_line_whose_texts_do_not_fit(ctest_t *test) {
    bankbook_line_t big = bbfx_line(1, bbfx_day("2026-10-15"), 100, 9);
    bankbook_line_t small = bbfx_line(1, bbfx_day("2026-10-15"), 100, 10);
    uint32_t line_id = 4, left;
    CHECK(test, bbfx_october(&g_fixture));
    while (BANKBOOK_POOL_BYTES - g_book.pool_used >= TEXTS_PER_LINE) {
        fold_line(line_id++, BANKBOOK_NAME_MAX, BANKBOOK_REFERENCE_MAX, BANKBOOK_PARTY_ACCOUNT_MAX);
    }
    left = BANKBOOK_POOL_BYTES - g_book.pool_used;
    CHECK(test, left < TEXTS_PER_LINE);
    big.name_len = BANKBOOK_NAME_MAX;
    big.reference_len = (uint8_t)(left - BANKBOOK_NAME_MAX + 1u);
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &big), BANKBOOK_REJECT_TEXTS_FULL);
    big.reference_len--;
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &big), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, g_book.pool_used, BANKBOOK_POOL_BYTES);
    small.party_account_len = 1;
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &small), BANKBOOK_REJECT_TEXTS_FULL);
    small.party_account_len = 0;
    CHECK_EQ_U64(test, bbfx_put_line(&g_fixture, &small), BBFX_ACCEPTED);
}

CTEST_SUITE("bankbook_capacity",
    {"the_17th_account_is_full_but_held_accounts_still_change",
     t_the_17th_account_is_full_but_held_accounts_still_change},
    {"the_1025th_statement_is_full_but_a_file_still_attaches",
     t_the_1025th_statement_is_full_but_a_file_still_attaches},
    {"the_16385th_line_is_full_but_a_reimport_makes_nothing", t_the_16385th_line_is_full_but_a_reimport_makes_nothing},
    {"the_pool_refuses_a_line_whose_texts_do_not_fit", t_the_pool_refuses_a_line_whose_texts_do_not_fit})
