#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { FILLER_MONTHS = 9, HELD_LINES = 107, NOVEMBER_DAYS = 30, LINE_CENTS = 200, FIRST_SEED = 1000 };

static const char add_pay_old[] =
    "{\"label\":\"pay-old\",\"kind\":\"payment_institution\",\"currency\":\"EUR\",\"iban\":\"LT12 3500 0100 0123 "
    "4567\",\"opened_date\":\"2025-03-01\"}";

static const char added_pay_old[] =
    "Added account 1 pay-old.\n"
    "Account 1 pay-old | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | no statement "
    "yet\n";

static const char add_wallet[] =
    "{\"label\":\"wallet-eur\",\"kind\":\"acquirer_wallet\",\"currency\":\"EUR\",\"iban\":\"bg18xmpl91550123456789\","
    "\"opened_date\":\"2025-06-01\"}";

static const char statement_args[] =
    "{\"account\":\"wallet-eur\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":2875.10,"
    "\"closing\":3120.55,\"line_count\":112,\"md5\":\"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5e\",\"source_file_id\":1388}";

static const char statement_example[] =
    "Recorded statement 14 of wallet-eur, 2026-11-01 to 2026-11-30: 112 lines expected, 2875.10 EUR to 3120.55 "
    "EUR.\n";

static const char held_line_args[] =
    "{\"statement_id\":14,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":14.10,\"bank_ref\":"
    "\"4d1c7a52-3b0e-4f6a-9d2c-8e7b6a5f4c3d\",\"seq\":108,\"kind\":\"card_settlement\",\"name\":\"Example Acquirer\"}]}";

static const char lines_args[] =
    "{\"account\":\"wallet-eur\",\"statement_id\":14,\"lines\":["
    "{\"booked_date\":\"2026-11-03\",\"amount\":12.50,\"bank_ref\":\"1f0e2d3c4b5a69788796a5b4c3d2e1f0\",\"seq\":109},"
    "{\"booked_date\":\"2026-11-03\",\"amount\":-0.30,\"bank_ref\":\"4D1C7A52-3B0E-4F6A-9D2C-8E7B6A5F4C3D\",\"seq\":110,"
    "\"kind\":\"fee\"},"
    "{\"booked_date\":\"2026-11-04\",\"amount\":-0.45,\"bank_ref\":\"908172635\",\"seq\":111,\"kind\":\"fee\"}]}";

static const char lines_example[] =
    "Statement 14 of wallet-eur: 2 recorded, 0 already held, 1 refused.\n"
    "- line 1 (2026-11-03 -0.30 EUR): a line with this bank_ref is held with other content\n"
    "Statement 14 is not complete yet: 110 of 112 lines, sum 240.15 EUR, expected 245.45 EUR.\n";

static const char close_example[] =
    "Changed account 1.\n"
    "Account 1 pay-old | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | closed "
    "2026-12-15 | last balance 0.00 EUR on 2026-12-15\n";

static const char accounts_example[] =
    "Accounts: 2.\n"
    "Account 1 pay-old | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | closed "
    "2026-12-15 | last balance 0.00 EUR on 2026-12-15\n"
    "  2026-10: covered\n"
    "  2026-11: covered\n"
    "  2026-12: covered\n"
    "Account 2 wallet-eur | acquirer wallet | EUR | IBAN BG18XMPL91550123456789 | opened 2025-06-01 | last balance "
    "3120.55 EUR on 2026-11-30\n"
    "  2026-10: covered\n"
    "  2026-11: statement 14 has no file\n"
    "  2026-12: no statement from 2026-12-01\n";

static const char *const filler_months[FILLER_MONTHS][2] = {
    {"2026-01-01", "2026-01-31"}, {"2026-02-01", "2026-02-28"}, {"2026-03-01", "2026-03-31"},
    {"2026-04-01", "2026-04-30"}, {"2026-05-01", "2026-05-31"}, {"2026-06-01", "2026-06-30"},
    {"2026-07-01", "2026-07-31"}, {"2026-08-01", "2026-08-31"}, {"2026-09-01", "2026-09-30"},
};

static bool pay_old_statements(void) {
    return btfx_statement(1, "2026-10-01", "2026-10-31", 0, 0, 0) == 1 && btfx_attach(1, 1201) &&
           btfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0) == 2 && btfx_attach(2, 1202) &&
           btfx_statement(1, "2026-12-01", "2026-12-15", 0, 0, 0) == 3 && btfx_attach(3, 1203);
}

static bool wallet_statements(void) {
    size_t month;
    if (btfx_statement(2, "2026-10-01", "2026-10-31", 287510, 287510, 0) != 4 || !btfx_attach(4, 1204)) return false;
    for (month = 0; month < FILLER_MONTHS; month++) {
        if (btfx_statement(2, filler_months[month][0], filler_months[month][1], 287510, 287510, 0) == 0) return false;
    }
    return btfx_book()->n_statements == 13;
}

static bool story_start(ctest_t *test) {
    CHECK(test, btfx_open(btfx_local("2026-12-01", 10, 0)));
    CHECK_EQ_STR(test, btfx_ok("set_bank_account", add_pay_old), added_pay_old);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("set_bank_account", add_wallet), 0), "Added account 2 wallet-eur.");
    CHECK_EQ_U64(test, btfx_files(1388), 1388);
    return pay_old_statements() && wallet_statements();
}

static bool story_lines(ctest_t *test) {
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", statement_args), statement_example);
    CHECK_EQ_U64(test, btfx_lines_on(14, btfx_day("2026-11-01"), NOVEMBER_DAYS, HELD_LINES, LINE_CENTS, FIRST_SEED),
                 HELD_LINES);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("submit_bank_lines", held_line_args), 0),
                 "Statement 14 of wallet-eur: 1 recorded, 0 already held, 0 refused.");
    CHECK_EQ_STR(test, btfx_ok("submit_bank_lines", lines_args), lines_example);
    return true;
}

static void t_the_examples_of_the_contract_are_exact(ctest_t *test) {
    CHECK(test, story_start(test));
    CHECK(test, story_lines(test));
    btfx_set_now(btfx_local("2026-12-16", 9, 0));
    CHECK_EQ_STR(test, btfx_ok("set_bank_account", "{\"account\":\"pay-old\",\"closed_date\":\"2026-12-15\"}"),
                 close_example);
    CHECK(test, btfx_line(14, "2026-11-20", 300, 5001) != 0);
    CHECK(test, btfx_line(14, "2026-11-21", 230, 5002) != 0);
    btfx_set_now(btfx_local("2026-12-18", 12, 0));
    CHECK_EQ_STR(test, btfx_ok("list_bank_accounts", "{}"), accounts_example);
    CHECK_EQ_STR(test, btfx_ok("list_bank_accounts", NULL), accounts_example);
}

static void t_the_same_lines_again_are_already_held(ctest_t *test) {
    CHECK(test, story_start(test));
    CHECK(test, story_lines(test));
    CHECK_EQ_STR(test, btfx_row(btfx_ok("submit_bank_lines", lines_args), 0),
                 "Statement 14 of wallet-eur: 0 recorded, 2 already held, 1 refused.");
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", statement_args), "Already recorded as statement 14.\n");
}

CTEST_SUITE("booktool_examples", {"the_examples_of_the_contract_are_exact", t_the_examples_of_the_contract_are_exact},
            {"the_same_lines_again_are_already_held", t_the_same_lines_again_are_already_held})
