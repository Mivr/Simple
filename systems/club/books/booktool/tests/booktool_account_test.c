#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { ARGS_BYTES = 256 };

static char g_args[ARGS_BYTES];
static char g_expected[ARGS_BYTES];

static bool world(void) {
    return btfx_open(btfx_local("2026-12-01", 10, 0)) &&
           btfx_account("pay-old", BANKBOOK_ACCOUNT_PAYMENT_INSTITUTION, BTFX_EUR, "LT123500010001234567",
                        "2025-03-01") == 1 &&
           btfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 1) == 1 && btfx_line(1, "2026-11-25", 500, 1) == 1;
}

static void t_an_account_is_added_with_its_currency_and_iban(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test,
                 btfx_ok("set_bank_account", "{\"label\":\"leva-bank\",\"kind\":\"bank\",\"currency\":\"BGN\",\"iban\":"
                                             "\"bg80 bnbg 9661 1020 3456 78\",\"opened_date\":\"2024-01-15\","
                                             "\"closed_date\":\"\"}"),
                 "Added account 2 leva-bank.\n"
                 "Account 2 leva-bank | bank | BGN | IBAN BG80BNBG96611020345678 | opened 2024-01-15 | no statement "
                 "yet\n");
    CHECK_EQ_STR(test,
                 btfx_ok("set_bank_account", "{\"label\":\"cash-box\",\"kind\":\"other\",\"currency\":\"USD\","
                                             "\"opened_date\":\"2024-01-15\",\"closed_date\":\"2026-06-30\"}"),
                 "Added account 3 cash-box.\n"
                 "Account 3 cash-box | other | USD | opened 2024-01-15 | closed 2026-06-30 | no statement yet\n");
    CHECK_EQ_U64(test, btfx_book()->n_accounts, 3);
}

static void t_a_change_keeps_what_is_not_given(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_ok("set_bank_account", "{\"account\":\"1\",\"label\":\"pay-main\",\"kind\":\"payment_"
                                                "institution\",\"iban\":\"lt12 3500 0100 0123 4567\"}"),
                 "Changed account 1.\n"
                 "Account 1 pay-main | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | "
                 "last balance 0.00 EUR on 2026-11-30\n");
    CHECK_EQ_STR(test, btfx_ok("set_bank_account", "{\"account\":\"pay-main\",\"closed_date\":\"2026-11-30\"}"),
                 "Changed account 1.\n"
                 "Account 1 pay-main | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | "
                 "closed 2026-11-30 | last balance 0.00 EUR on 2026-11-30\n");
    CHECK_EQ_STR(test, btfx_row(btfx_ok("set_bank_account", "{\"account\":\"pay-main\",\"closed_date\":\"\"}"), 1),
                 "Account 1 pay-main | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | "
                 "last balance 0.00 EUR on 2026-11-30");
}

static void t_the_same_values_again_change_nothing(ctest_t *test) {
    CHECK(test, world());
    snprintf(g_args, sizeof g_args, "{\"account\":\"pay-old\",\"label\":\"pay-old\",\"opened_date\":\"2025-03-01\"}");
    CHECK_EQ_STR(test, btfx_ok("set_bank_account", g_args), "Unchanged.\n" "Account 1 pay-old | payment institution | "
                                                         "EUR | IBAN LT123500010001234567 | opened 2025-03-01 | last "
                                                         "balance 0.00 EUR on 2026-11-30\n");
    CHECK_EQ_U64(test, btfx_submits(), 1);
}

static void t_days_that_leave_lines_outside_are_refused_with_the_first_day(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_error("set_bank_account", "{\"account\":\"pay-old\",\"opened_date\":\"2026-11-10\"}"),
                 "Refused: account 1 has lines or statements outside those days (first 2026-11-01); nothing "
                 "changed.\n");
    CHECK_EQ_STR(test, btfx_error("set_bank_account", "{\"account\":\"pay-old\",\"closed_date\":\"2026-11-20\"}"),
                 "Refused: account 1 has lines or statements outside those days (first 2026-11-21); nothing "
                 "changed.\n");
    CHECK(test, btfx_statement(1, "2026-12-01", "2026-12-31", 500, 500, 0) == 2);
    CHECK_EQ_STR(test, btfx_error("set_bank_account", "{\"account\":\"pay-old\",\"closed_date\":\"2026-11-27\"}"),
                 "Refused: account 1 has lines or statements outside those days (first 2026-11-28); nothing "
                 "changed.\n");
    CHECK(test, btfx_void_statement(1) && btfx_void_statement(2));
    CHECK_EQ_STR(test, btfx_error("set_bank_account", "{\"account\":\"pay-old\",\"closed_date\":\"2026-11-24\"}"),
                 "Refused: account 1 has lines or statements outside those days (first 2026-11-25); nothing "
                 "changed.\n");
}

static void t_a_closed_day_before_the_opened_day_is_refused(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_error("set_bank_account", "{\"account\":\"pay-old\",\"closed_date\":\"2025-02-28\"}"),
                 "Refused: closed_date is before opened_date; nothing changed.\n");
    CHECK_EQ_STR(test,
                 btfx_error("set_bank_account", "{\"label\":\"late\",\"kind\":\"bank\",\"currency\":\"EUR\","
                                                "\"opened_date\":\"2026-02-01\",\"closed_date\":\"2026-01-31\"}"),
                 "Refused: closed_date is before opened_date; nothing changed.\n");
}

static void t_the_seventeenth_account_is_refused(ctest_t *test) {
    size_t position;
    CHECK(test, world());
    for (position = 2; position <= BANKBOOK_ACCOUNTS_CAP; position++) {
        snprintf(g_args, sizeof g_args,
                 "{\"label\":\"bank-%zu\",\"kind\":\"bank\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\"}",
                 position);
        snprintf(g_expected, sizeof g_expected, "Added account %zu bank-%zu.", position, position);
        CHECK_EQ_STR(test, btfx_row(btfx_ok("set_bank_account", g_args), 0), g_expected);
    }
    CHECK_EQ_U64(test, btfx_book()->n_accounts, BANKBOOK_ACCOUNTS_CAP);
    CHECK_EQ_STR(test,
                 btfx_error("set_bank_account",
                            "{\"label\":\"one-more\",\"kind\":\"bank\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\"}"),
                 "Refused: the list of accounts is full (16); nothing changed.\n");
}

static void t_rejections_from_the_sink_are_worded(ctest_t *test) {
    static const char change[] = "{\"account\":\"pay-old\",\"label\":\"pay-new\"}";
    CHECK(test, world());
    btfx_forge_rejection(BANKBOOK_PUT_ACCOUNT, BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_STR(test, btfx_error("set_bank_account", change), "Refused: account 1 is not known; nothing changed.\n");
    btfx_forge_rejection(BANKBOOK_PUT_ACCOUNT, BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_STR(test, btfx_error("set_bank_account", change),
                 "Refused: the account is not valid (a field outside its limits); nothing changed.\n");
    btfx_forge_rejection(BANKBOOK_PUT_ACCOUNT, BANKBOOK_REJECT_FIXED);
    CHECK_EQ_STR(test, btfx_error("set_bank_account", change),
                 "Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.\n");
    btfx_forge_rejection(BANKBOOK_PUT_ACCOUNT, 99);
    CHECK_EQ_STR(test, btfx_error("set_bank_account", change),
                 "Refused: the change is not valid (reason 99); nothing changed.\n");
    btfx_forge_rejection(0, 0);
    btfx_fail_submit(1);
    CHECK_EQ_STR(test, btfx_error("set_bank_account", change), "Not changed: the change could not be recorded.\n");
    btfx_fail_submit(1);
    CHECK_EQ_STR(test,
                 btfx_error("set_bank_account",
                            "{\"label\":\"new\",\"kind\":\"bank\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\"}"),
                 "Not added: the change could not be recorded.\n");
    btfx_forge_silence(BANKBOOK_PUT_ACCOUNT);
    CHECK_EQ_STR(test, btfx_ok("set_bank_account", change), "Unchanged.\n" "Account 1 pay-old | payment institution | "
                                                         "EUR | IBAN LT123500010001234567 | opened 2025-03-01 | last "
                                                         "balance 0.00 EUR on 2026-11-30\n");
}

static void t_balances_in_other_currencies_show_their_euro_value(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_account("leva", BANKBOOK_ACCOUNT_BANK, BTFX_BGN, NULL, "2026-01-01") == 2);
    CHECK(test, btfx_account("dollars", BANKBOOK_ACCOUNT_BANK, BTFX_USD, NULL, "2026-01-01") == 3);
    CHECK(test, btfx_statement(2, "2026-11-01", "2026-11-30", 0, -48075, 0) == 2);
    CHECK(test, btfx_statement(3, "2026-11-01", "2026-11-30", 0, 1200, 0) == 3);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("set_bank_account", "{\"account\":\"leva\",\"label\":\"leva-main\"}"), 1),
                 "Account 2 leva-main | bank | BGN | opened 2026-01-01 | last balance -480.75 BGN (-245.80 EUR) on "
                 "2026-11-30");
    CHECK_EQ_STR(test, btfx_row(btfx_ok("set_bank_account", "{\"account\":\"3\",\"label\":\"usd\"}"), 1),
                 "Account 3 usd | bank | USD | opened 2026-01-01 | last balance 12.00 USD (no euro value) on "
                 "2026-11-30");
}

CTEST_SUITE("booktool_account",
            {"an_account_is_added_with_its_currency_and_iban", t_an_account_is_added_with_its_currency_and_iban},
            {"a_change_keeps_what_is_not_given", t_a_change_keeps_what_is_not_given},
            {"the_same_values_again_change_nothing", t_the_same_values_again_change_nothing},
            {"days_that_leave_lines_outside_are_refused_with_the_first_day",
             t_days_that_leave_lines_outside_are_refused_with_the_first_day},
            {"a_closed_day_before_the_opened_day_is_refused", t_a_closed_day_before_the_opened_day_is_refused},
            {"the_seventeenth_account_is_refused", t_the_seventeenth_account_is_refused},
            {"rejections_from_the_sink_are_worded", t_rejections_from_the_sink_are_worded},
            {"balances_in_other_currencies_show_their_euro_value",
             t_balances_in_other_currencies_show_their_euro_value})
