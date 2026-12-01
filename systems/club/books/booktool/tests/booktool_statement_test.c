#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

static const char k_typed[] =
    "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":12.5,"
    "\"line_count\":1}";
static const char k_from_file[] =
    "{\"account\":\"1\",\"from_date\":\"2026-10-01\",\"to_date\":\"2026-10-31\",\"opening\":-3.5,\"closing\":0,"
    "\"line_count\":0,\"md5\":\"00112233445566778899AABBCCDDEEFF\",\"file_id\":2,\"source_file_id\":2}";
static const uint8_t k_md5[BANKBOOK_CHECKSUM_BYTES] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                                       0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
static const uint8_t k_zero[BANKBOOK_CHECKSUM_BYTES] = {0};

static bool world(void) {
    return btfx_open(btfx_local("2026-12-01", 10, 0)) &&
           btfx_account("pay-old", BANKBOOK_ACCOUNT_PAYMENT_INSTITUTION, BTFX_EUR, NULL, "2025-03-01") == 1 &&
           btfx_account("leva", BANKBOOK_ACCOUNT_BANK, BTFX_BGN, NULL, "2026-01-01") == 2 && btfx_files(5) == 5;
}

static void t_a_typed_and_a_parsed_statement_are_recorded(ctest_t *test) {
    const bankbook_statement_t *held;
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", k_typed),
                 "Recorded statement 1 of pay-old, 2026-11-01 to 2026-11-30: 1 line expected, 0.00 EUR to 12.50 "
                 "EUR.\n");
    held = bankbook_statement(btfx_book(), 1);
    CHECK(test, held != NULL && held->source == BANKBOOK_SOURCE_TYPED && held->file == 0 && held->n_lines == 1);
    CHECK(test, held != NULL && memcmp(held->checksum, k_zero, sizeof k_zero) == 0 && held->closing_cents == 1250);
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", k_from_file),
                 "Recorded statement 2 of pay-old, 2026-10-01 to 2026-10-31: 0 lines expected, -3.50 EUR to 0.00 "
                 "EUR.\n");
    held = bankbook_statement(btfx_book(), 2);
    CHECK(test, held != NULL && held->source == BANKBOOK_SOURCE_FILE && held->file == 2 && held->source_file == 0);
    CHECK(test, held != NULL && memcmp(held->checksum, k_md5, sizeof k_md5) == 0 && held->opening_cents == -350);
}

static void t_a_source_file_and_a_foreign_currency_are_kept(ctest_t *test) {
    const bankbook_statement_t *held;
    CHECK(test, world());
    CHECK_EQ_STR(test,
                 btfx_ok("submit_bank_statement",
                         "{\"account\":\"leva\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":"
                         "480.75,\"closing\":100000000,\"line_count\":40,\"md5\":\"ffeeddccbbaa99887766554433221100\","
                         "\"entered\":\"file\",\"source_file_id\":3}"),
                 "Recorded statement 1 of leva, 2026-11-01 to 2026-11-30: 40 lines expected, 480.75 BGN (245.80 EUR) "
                 "to 100000000.00 BGN (51129188.12 EUR).\n");
    held = bankbook_statement(btfx_book(), 1);
    CHECK(test, held != NULL && held->source_file == 3 && held->file == 0 && held->checksum[0] == 0xFF);
}

static void t_a_retry_names_the_statement_already_held(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_row(btfx_ok("submit_bank_statement", k_typed), 0) + 0,
                 "Recorded statement 1 of pay-old, 2026-11-01 to 2026-11-30: 1 line expected, 0.00 EUR to 12.50 EUR.");
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", k_typed), "Already recorded as statement 1.\n");
    CHECK_EQ_U64(test, btfx_book()->n_statements, 1);
}

static void t_a_file_is_attached_also_in_a_closed_month(ctest_t *test) {
    static const char attach[] = "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":4}";
    CHECK(test, world());
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0) == 1);
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", attach), "Attached file 4 to statement 1.\n");
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", attach), "Unchanged: statement 1 already has file 4.\n");
    CHECK(test, btfx_close_month("2026-11-01"));
    CHECK_EQ_STR(test, btfx_ok("submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":5}"),
                 "Attached file 5 to statement 1.\n");
    CHECK_EQ_U64(test, bankbook_statement(btfx_book(), 1)->file, 5);
}

static void t_days_the_account_was_not_active_are_refused(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test,
                 btfx_error("submit_bank_statement", "{\"account\":\"pay-old\",\"from_date\":\"2025-02-20\",\"to_date\":"
                                                     "\"2025-03-19\",\"opening\":0,\"closing\":0,\"line_count\":0}"),
                 "Refused: pay-old was not active on 2025-02-20; nothing changed.\n");
    CHECK(test, btfx_close_account(2, "2026-11-30"));
    CHECK_EQ_STR(test,
                 btfx_error("submit_bank_statement", "{\"account\":\"leva\",\"from_date\":\"2026-11-15\",\"to_date\":"
                                                     "\"2026-12-05\",\"opening\":0,\"closing\":0,\"line_count\":0}"),
                 "Refused: leva was not active on 2026-12-05; nothing changed.\n");
}

static void t_a_closed_month_in_the_range_is_named(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_close_month("2026-10-01"));
    CHECK_EQ_STR(test,
                 btfx_error("submit_bank_statement", "{\"account\":\"pay-old\",\"from_date\":\"2026-09-20\",\"to_date\":"
                                                     "\"2026-10-10\",\"opening\":0,\"closing\":0,\"line_count\":0}"),
                 "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
}

static void t_four_hundred_days_are_the_longest_statement(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test,
                 btfx_row(btfx_ok("submit_bank_statement",
                                  "{\"account\":\"pay-old\",\"from_date\":\"2025-03-01\",\"to_date\":\"2026-04-04\","
                                  "\"opening\":0,\"closing\":0,\"line_count\":0}"),
                          0),
                 "Recorded statement 1 of pay-old, 2025-03-01 to 2026-04-04: 0 lines expected, 0.00 EUR to 0.00 EUR.");
}

static void forged(ctest_t *test, uint8_t reason, const char *arguments, const char *expected) {
    btfx_forge_rejection(BANKBOOK_PUT_STATEMENT, reason);
    CHECK_EQ_STR(test, btfx_error("submit_bank_statement", arguments), expected);
}

static void t_rejections_from_the_sink_are_worded(ctest_t *test) {
    static const char attach[] = "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":4}";
    CHECK(test, world());
    CHECK(test, btfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0) == 1);
    forged(test, BANKBOOK_REJECT_CHANGED, attach, "Refused: statement 1 differs; only file_id can be set. Nothing changed.\n");
    forged(test, BANKBOOK_REJECT_BAD_DATE, k_typed,
           "Refused: the days are not valid (to_date before from_date, or more than 400 days); nothing changed.\n");
    forged(test, BANKBOOK_REJECT_BAD_AMOUNT, k_typed, "Refused: a balance is above 100000000 in size; nothing changed.\n");
    forged(test, BANKBOOK_REJECT_UNKNOWN, k_typed, "Refused: the account or statement is not known; nothing changed.\n");
    forged(test, BANKBOOK_REJECT_FULL, k_typed, "Refused: the list of statements is full (1024); nothing changed.\n");
    forged(test, BANKBOOK_REJECT_BAD_FIELD, k_typed,
           "Refused: the statement is not valid (a field outside its limits); nothing changed.\n");
    forged(test, BANKBOOK_REJECT_CLOSED, k_typed, "Refused: 2026-11 is closed; reopen it first. Nothing changed.\n");
    forged(test, BANKBOOK_REJECT_NOT_ACTIVE, k_typed, "Refused: pay-old was not active on 2026-11-01; nothing changed.\n");
    btfx_forge_rejection(0, 0);
    btfx_fail_submit(1);
    CHECK_EQ_STR(test, btfx_error("submit_bank_statement", k_typed), "Not recorded: the change could not be recorded.\n");
    btfx_forge_silence(BANKBOOK_PUT_STATEMENT);
    CHECK_EQ_STR(test, btfx_error("submit_bank_statement", k_typed), "Not recorded: the change could not be recorded.\n");
    CHECK_EQ_U64(test, btfx_book()->n_statements, 1);
}

CTEST_SUITE("booktool_statement",
            {"a_typed_and_a_parsed_statement_are_recorded", t_a_typed_and_a_parsed_statement_are_recorded},
            {"a_source_file_and_a_foreign_currency_are_kept", t_a_source_file_and_a_foreign_currency_are_kept},
            {"a_retry_names_the_statement_already_held", t_a_retry_names_the_statement_already_held},
            {"a_file_is_attached_also_in_a_closed_month", t_a_file_is_attached_also_in_a_closed_month},
            {"days_the_account_was_not_active_are_refused", t_days_the_account_was_not_active_are_refused},
            {"a_closed_month_in_the_range_is_named", t_a_closed_month_in_the_range_is_named},
            {"four_hundred_days_are_the_longest_statement", t_four_hundred_days_are_the_longest_statement},
            {"rejections_from_the_sink_are_worded", t_rejections_from_the_sink_are_worded})
