#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static bankbook_account_t main_bank(void) {
    return bbfx_account("main-bank", BBFX_EUR, bbfx_day("2026-01-01"));
}

static uint8_t put(const bankbook_account_t *account) {
    return bbfx_put_account(&g_fixture, account);
}

static uint8_t fresh_put(const bankbook_account_t *account) {
    bbfx_reset(&g_fixture);
    return put(account);
}

static void t_a_new_account_gets_the_next_id(ctest_t *test) {
    bankbook_account_t first = main_bank();
    bankbook_account_t second = bbfx_account("cards-wallet", BBFX_EUR, bbfx_day("2026-03-01"));
    second.kind = BANKBOOK_ACCOUNT_ACQUIRER_WALLET;
    second.iban_len = 0;
    memset(second.iban, 0, sizeof second.iban);
    CHECK_EQ_U64(test, fresh_put(&first), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put(&second), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, g_book.n_accounts, 2);
    CHECK_EQ_U64(test, bankbook_account(&g_book, 2)->account, 2);
    CHECK_EQ_U64(test, bankbook_account(&g_book, 2)->kind, BANKBOOK_ACCOUNT_ACQUIRER_WALLET);
    CHECK_EQ_U64(test, bankbook_account(&g_book, 1)->opened_day, bbfx_day("2026-01-01"));
}

static void t_the_label_and_the_closed_day_can_change(ctest_t *test) {
    bankbook_account_t account = main_bank();
    CHECK_EQ_U64(test, fresh_put(&account), BBFX_ACCEPTED);
    account.account = 1;
    memset(account.label, 0, sizeof account.label);
    memcpy(account.label, "old-bank", 8);
    account.label_len = 8;
    account.closed_day = bbfx_day("2026-12-31");
    CHECK_EQ_U64(test, put(&account), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put(&account), BBFX_NOTHING);
    CHECK_EQ_U64(test, bankbook_account(&g_book, 1)->closed_day, bbfx_day("2026-12-31"));
    CHECK_EQ_U64(test, bankbook_account_by_label(&g_book, core_str_from_cstr("old-bank")), 1);
    CHECK_EQ_U64(test, bankbook_account_by_label(&g_book, core_str_from_cstr("main-bank")), 0);
    CHECK_EQ_U64(test, g_book.n_accounts, 1);
}

static void t_kind_currency_and_iban_are_fixed(ctest_t *test) {
    bankbook_account_t account = main_bank();
    bankbook_account_t changed;
    CHECK_EQ_U64(test, fresh_put(&account), BBFX_ACCEPTED);
    account.account = 1;
    changed = account;
    changed.kind = BANKBOOK_ACCOUNT_OTHER;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_FIXED);
    changed = account;
    changed.currency = BBFX_BGN;
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_FIXED);
    changed = account;
    changed.iban[5] = 'Z';
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_FIXED);
    changed = account;
    changed.iban_len = 0;
    memset(changed.iban, 0, sizeof changed.iban);
    CHECK_EQ_U64(test, put(&changed), BANKBOOK_REJECT_FIXED);
    CHECK_EQ_U64(test, g_book.n_rejected, 4);
}

static void t_a_closed_day_before_a_held_line_is_refused(ctest_t *test) {
    bankbook_account_t account = main_bank();
    CHECK(test, bbfx_october(&g_fixture));
    account.account = 1;
    account.closed_day = bbfx_day("2026-10-15");
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_HAS_LINES);
    account.closed_day = bbfx_day("2026-10-31");
    CHECK_EQ_U64(test, put(&account), BBFX_ACCEPTED);
    account.opened_day = bbfx_day("2026-10-02");
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_HAS_LINES);
}

static void t_a_closed_day_before_a_held_statement_is_refused(ctest_t *test) {
    bankbook_account_t account = main_bank();
    bankbook_statement_t empty =
        bbfx_statement(1, bbfx_day("2026-11-01"), bbfx_day("2026-11-30"), 122500, 122500);
    CHECK(test, bbfx_october(&g_fixture));
    CHECK_EQ_U64(test, bbfx_put_statement(&g_fixture, &empty), BBFX_ACCEPTED);
    account.account = 1;
    account.closed_day = bbfx_day("2026-11-29");
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_HAS_LINES);
    account.closed_day = bbfx_day("2026-11-30");
    CHECK_EQ_U64(test, put(&account), BBFX_ACCEPTED);
}

static void t_bad_fields_are_refused(ctest_t *test) {
    bankbook_account_t account = main_bank();
    account.kind = 5;
    CHECK_EQ_U64(test, fresh_put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.currency = 0;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account.currency = 1000;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.label[0] = '1';
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.label[4] = 'B';
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.label[12] = 'x';
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.label_len = 0;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.iban[3] = 'a';
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.iban_len = 14;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.reserved = 1;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    account = main_bank();
    account.reserved2[1] = 1;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, g_book.n_accounts, 0);
}

static void t_bad_days_are_refused(ctest_t *test) {
    bankbook_account_t account = main_bank();
    account.opened_day = BANKBOOK_DAY_MIN - 1;
    CHECK_EQ_U64(test, fresh_put(&account), BANKBOOK_REJECT_BAD_DATE);
    account = main_bank();
    account.closed_day = account.opened_day - 1;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_DATE);
    account.closed_day = BANKBOOK_DAY_MAX + 1;
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_DATE);
    account.closed_day = account.opened_day;
    CHECK_EQ_U64(test, put(&account), BBFX_ACCEPTED);
}

static void t_an_unknown_account_and_a_taken_label_are_refused(ctest_t *test) {
    bankbook_account_t account = main_bank();
    bankbook_account_t other = bbfx_account("other-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    ev_t out[BBFX_FACTS_CAP];
    CHECK_EQ_U64(test, fresh_put(&account), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put(&account), BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, put(&other), BBFX_ACCEPTED);
    other.account = 2;
    memcpy(other.label, "main-bank\0", 10);
    other.label_len = 9;
    CHECK_EQ_U64(test, put(&other), BANKBOOK_REJECT_BAD_FIELD);
    account.account = 3;
    CHECK_EQ_U64(test, bbfx_run(&g_fixture, BANKBOOK_PUT_ACCOUNT, &account, sizeof account, out), 1);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).reason, BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).id, 3);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).command, BANKBOOK_PUT_ACCOUNT);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).day, 0);
}

static void t_a_fact_copies_corr_and_time_of_its_command(ctest_t *test) {
    bankbook_account_t account = main_bank();
    ev_t command = bbfx_ev(BANKBOOK_PUT_ACCOUNT, &account, sizeof account);
    ev_t out[BBFX_FACTS_CAP];
    bbfx_reset(&g_fixture);
    command.h.corr = 77;
    command.h.mono_ms = 123456;
    CHECK_EQ_U64(test, bbfx_react(&g_fixture, &command, out), 1);
    CHECK_EQ_U64(test, out[0].h.type, BANKBOOK_ACCOUNT_SET);
    CHECK_EQ_U64(test, out[0].h.corr, 77);
    CHECK_EQ_U64(test, out[0].h.mono_ms, 123456);
}

CTEST_SUITE("bankbook_account",
    {"a_new_account_gets_the_next_id", t_a_new_account_gets_the_next_id},
    {"the_label_and_the_closed_day_can_change", t_the_label_and_the_closed_day_can_change},
    {"kind_currency_and_iban_are_fixed", t_kind_currency_and_iban_are_fixed},
    {"a_closed_day_before_a_held_line_is_refused", t_a_closed_day_before_a_held_line_is_refused},
    {"a_closed_day_before_a_held_statement_is_refused", t_a_closed_day_before_a_held_statement_is_refused},
    {"bad_fields_are_refused", t_bad_fields_are_refused},
    {"bad_days_are_refused", t_bad_days_are_refused},
    {"an_unknown_account_and_a_taken_label_are_refused", t_an_unknown_account_and_a_taken_label_are_refused},
    {"a_fact_copies_corr_and_time_of_its_command", t_a_fact_copies_corr_and_time_of_its_command})
