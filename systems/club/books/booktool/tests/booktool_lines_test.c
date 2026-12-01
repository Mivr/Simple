#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { ARGS_BYTES = 2048, LONG_TEXT = 200, NAME_ASCII = 139 };

static char g_args[ARGS_BYTES];
static char g_long[LONG_TEXT + 1];

static const char k_first[] =
    "{\"booked_date\":\"2026-11-03\",\"amount\":4.00,\"bank_ref\":\"1001\",\"seq\":1,\"kind\":\"transfer_in\","
    "\"name\":\"Вера Иванова\",\"reference\":\"Rent share\",\"party_account\":\"bg80 bnbg 9661 1020 3456 78\","
    "\"balance_after\":4,\"subtype\":3}";
static const char k_second[] = "{\"booked_date\":\"2026-11-04\",\"amount\":5.00,\"bank_ref\":\"1002\",\"seq\":2}";
static const char k_outside[] = "{\"booked_date\":\"2026-12-02\",\"amount\":1.00,\"bank_ref\":\"1003\",\"seq\":3}";
static const char k_last[] = "{\"booked_date\":\"2026-11-30\",\"amount\":1.00,\"bank_ref\":\"1004\",\"seq\":3}";

static bool world(void) {
    return btfx_open(btfx_local("2026-12-01", 10, 0)) &&
           btfx_account("wallet", BANKBOOK_ACCOUNT_ACQUIRER_WALLET, BTFX_EUR, NULL, "2025-06-01") == 1 &&
           btfx_account("leva", BANKBOOK_ACCOUNT_BANK, BTFX_BGN, NULL, "2025-06-01") == 2 &&
           btfx_statement(1, "2026-11-01", "2026-11-30", 0, 1000, 3) == 1 &&
           btfx_statement(2, "2026-11-01", "2026-11-30", 0, 0, 0) == 2;
}

static const char *batch(uint32_t statement, const char *first, const char *second, const char *third) {
    snprintf(g_args, sizeof g_args, "{\"statement_id\":%u,\"lines\":[%s%s%s%s%s]}", statement, first,
             second == NULL ? "" : ",", second == NULL ? "" : second, third == NULL ? "" : ",",
             third == NULL ? "" : third);
    return g_args;
}

static bool text_is(uint32_t line, uint8_t field, const char *expected) {
    core_str_t held = bankbook_text(btfx_book(), line, field);
    return held.len == strlen(expected) && memcmp(held.ptr, expected, held.len) == 0;
}

static void t_lines_are_recorded_held_and_refused_in_one_call(ctest_t *test) {
    const bankbook_line_t *line;
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_ok("submit_bank_lines", batch(1, k_first, NULL, NULL)),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 0 refused.\n"
                 "Statement 1 is not complete yet: 1 of 3 lines, sum 4.00 EUR, expected 10.00 EUR.\n");
    CHECK_EQ_U64(test, btfx_submits(), 4);
    CHECK(test, text_is(1, BANKBOOK_TEXT_NAME, "Вера Иванова") && text_is(1, BANKBOOK_TEXT_REFERENCE, "Rent share"));
    CHECK(test, text_is(1, BANKBOOK_TEXT_PARTY_ACCOUNT, "BG80BNBG96611020345678"));
    line = bankbook_line(btfx_book(), 1);
    CHECK(test, line != NULL && line->kind == BANKBOOK_KIND_TRANSFER_IN && line->balance_cents == 400);
    CHECK(test, line != NULL && line->subtype == 3 && line->rows == 1 && line->flags == 0 && line->value_day == 0);
    CHECK_EQ_STR(test, btfx_ok("submit_bank_lines", batch(1, k_second, k_first, k_outside)),
                 "Statement 1 of wallet: 1 recorded, 1 already held, 1 refused.\n"
                 "- line 2 (2026-12-02 1.00 EUR): a date is outside its limits (the days of the statement, at most "
                 "400 days, value_date within 7 days)\n"
                 "Statement 1 is not complete yet: 2 of 3 lines, sum 9.00 EUR, expected 10.00 EUR.\n");
    CHECK_EQ_U64(test, btfx_submits(), 7);
    CHECK_EQ_STR(test, btfx_ok("submit_bank_lines", batch(1, k_last, NULL, NULL)),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 0 refused.\n"
                 "Statement 1 is complete: 3 lines, 10.00 EUR from 0.00 EUR to 10.00 EUR.\n");
}

static void t_nothing_recorded_or_held_is_an_error(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, btfx_void_statement(2));
    CHECK_EQ_STR(test,
                 btfx_error("submit_bank_lines",
                            batch(2, "{\"booked_date\":\"2026-11-05\",\"amount\":-480.75,\"bank_ref\":\"77\",\"seq\":1}",
                                  NULL, NULL)),
                 "Statement 2 of leva: 0 recorded, 0 already held, 1 refused.\n"
                 "- line 0 (2026-11-05 -480.75 BGN (-245.80 EUR)): statement 2 is voided\n"
                 "Statement 2 is not complete yet: 0 of 0 lines, sum 0.00 BGN, expected 0.00 BGN.\n");
    CHECK(test, btfx_close_month("2026-11-01"));
    CHECK_EQ_STR(test, btfx_row(btfx_error("submit_bank_lines", batch(1, k_second, NULL, NULL)), 1),
                 "- line 0 (2026-11-04 5.00 EUR): 2026-11 is closed; reopen it first");
}

static void t_rejections_and_failures_of_a_line_are_worded(ctest_t *test) {
    CHECK(test, world());
    btfx_forge_rejection(BANKBOOK_PUT_LINE, BANKBOOK_REJECT_NOT_ACTIVE);
    CHECK_EQ_STR(test, btfx_row(btfx_error("submit_bank_lines", batch(1, k_second, NULL, NULL)), 1),
                 "- line 0 (2026-11-04 5.00 EUR): wallet was not active on 2026-11-04");
    btfx_forge_rejection(BANKBOOK_PUT_LINE, BANKBOOK_REJECT_CHANGED);
    CHECK_EQ_STR(test, btfx_row(btfx_error("submit_bank_lines", batch(1, k_second, NULL, NULL)), 1),
                 "- line 0 (2026-11-04 5.00 EUR): a line with this bank_ref is held with other content");
    btfx_forge_rejection(BANKBOOK_PUT_LINE, BANKBOOK_REJECT_FULL);
    CHECK_EQ_STR(test, btfx_row(btfx_error("submit_bank_lines", batch(1, k_second, NULL, NULL)), 1),
                 "- line 0 (2026-11-04 5.00 EUR): the list of bank lines is full (16384)");
    btfx_forge_rejection(BANKBOOK_PUT_LINE, BANKBOOK_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(test, btfx_row(btfx_error("submit_bank_lines", batch(1, k_second, NULL, NULL)), 1),
                 "- line 0 (2026-11-04 5.00 EUR): the text store of the bank books is full");
    btfx_forge_rejection(0, 0);
    btfx_fail_submit(2);
    CHECK_EQ_STR(test, btfx_ok("submit_bank_lines", batch(1, k_second, k_last, NULL)),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 1 refused.\n"
                 "- line 1 (2026-11-30 1.00 EUR): could not be recorded\n"
                 "Statement 1 is not complete yet: 1 of 3 lines, sum 5.00 EUR, expected 10.00 EUR.\n");
}

static void t_texts_stop_at_the_first_part_not_recorded(ctest_t *test) {
    CHECK(test, world());
    btfx_forge_rejection(BANKBOOK_PUT_TEXT, BANKBOOK_REJECT_TEXT_ORDER);
    CHECK_EQ_STR(test, btfx_ok("submit_bank_lines", batch(1, k_first, NULL, NULL)),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 0 refused.\n"
                 "- line 0: its name was not recorded completely (a text part came out of order).\n"
                 "Statement 1 is not complete yet: 1 of 3 lines, sum 4.00 EUR, expected 10.00 EUR.\n");
    CHECK_EQ_U64(test, btfx_submits(), 2);
    btfx_forge_rejection(0, 0);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("submit_bank_lines", batch(1, k_last, NULL, NULL)), 0),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 0 refused.");
    btfx_fail_submit(3);
    CHECK_EQ_STR(test,
                 btfx_row(btfx_ok("submit_bank_lines",
                                  batch(1, "{\"booked_date\":\"2026-11-05\",\"amount\":1,\"bank_ref\":\"1005\",\"seq\":"
                                           "4,\"name\":\"Ice\",\"reference\":\"Order 7\"}",
                                        NULL, NULL)),
                          1),
                 "- line 0: its reference was not recorded completely (could not be recorded).");
    btfx_forge_silence(BANKBOOK_PUT_TEXT);
    CHECK_EQ_STR(test,
                 btfx_row(btfx_ok("submit_bank_lines",
                                  batch(1, "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"1006\",\"seq\":"
                                           "5,\"party_account\":\"DE02120300000000202051\"}",
                                        NULL, NULL)),
                          1),
                 "- line 0: its party account was not recorded completely (could not be recorded).");
}

static void t_long_texts_are_cut_on_a_character_boundary(ctest_t *test) {
    const bankbook_line_t *line;
    CHECK(test, world());
    memset(g_long, 'r', LONG_TEXT);
    g_long[LONG_TEXT] = 0;
    snprintf(g_args, sizeof g_args,
             "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"9\",\"seq\":1,"
             "\"name\":\"%.*s\xc3\xa9\",\"reference\":\"%s\"}]}",
             NAME_ASCII, g_long, g_long);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("submit_bank_lines", g_args), 0),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 0 refused.");
    line = bankbook_line(btfx_book(), 1);
    CHECK(test, line != NULL && line->name_len == NAME_ASCII && line->reference_len == BANKBOOK_REFERENCE_MAX);
    CHECK(test, line != NULL && line->flags == (BANKBOOK_LINE_NAME_CUT | BANKBOOK_LINE_REFERENCE_CUT));
    CHECK_EQ_U64(test, bankbook_text(btfx_book(), 1, BANKBOOK_TEXT_NAME).len, NAME_ASCII);
    CHECK_EQ_U64(test, bankbook_text(btfx_book(), 1, BANKBOOK_TEXT_REFERENCE).len, BANKBOOK_REFERENCE_MAX);
}

static bool ref_is(uint32_t line, const char *hex) {
    const bankbook_line_t *held = bankbook_line(btfx_book(), line);
    char shown[2 * BANKBOOK_REF_BYTES + 1];
    size_t position;
    if (held == NULL) return false;
    for (position = 0; position < BANKBOOK_REF_BYTES; position++) {
        snprintf(shown + 2 * position, 3, "%02x", held->bank_ref[position]);
    }
    return strcmp(shown, hex) == 0;
}

static const char k_nightly[] =
    "{\"booked_date\":\"2026-11-06\",\"amount\":2,\"bank_ref\":\"agg|wallet|2026-11-05|0\",\"seq\":1,\"rows\":12,"
    "\"night\":\"2026-11-05\",\"kind\":\"card_settlement\"}";
static const char k_same_day[] =
    "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"21\",\"seq\":2,\"value_date\":\"2026-11-06\"}";
static const char k_later_value[] =
    "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"22\",\"seq\":3,\"value_date\":\"2026-11-09\"}";
static const char k_null_night[] =
    "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"22\",\"seq\":3,\"night\":null}";

static void t_a_nightly_sum_keeps_its_night_and_rows(ctest_t *test) {
    const bankbook_line_t *line;
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", batch(1, k_nightly, k_same_day, k_null_night)),
                 "lines[2].night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n");
    CHECK_EQ_STR(test, btfx_row(btfx_ok("submit_bank_lines", batch(1, k_nightly, k_same_day, k_later_value)), 0),
                 "Statement 1 of wallet: 3 recorded, 0 already held, 0 refused.");
    line = bankbook_line(btfx_book(), 1);
    CHECK(test, line != NULL && line->flags == BANKBOOK_LINE_AGGREGATE && line->rows == 12);
    CHECK(test, line != NULL && line->value_day == btfx_day("2026-11-05") && line->kind == BANKBOOK_KIND_CARD_SETTLEMENT);
    CHECK(test, ref_is(1, "eb222c8afa666fe0c6a789a47a78bee8"));
    line = bankbook_line(btfx_book(), 2);
    CHECK(test, line != NULL && line->value_day == 0 && line->flags == 0);
    line = bankbook_line(btfx_book(), 3);
    CHECK(test, line != NULL && line->value_day == btfx_day("2026-11-09"));
}

static void t_a_bank_ref_of_no_known_form_is_hashed(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test,
                 btfx_row(btfx_ok("submit_bank_lines",
                                  batch(1, "{\"booked_date\":\"2026-11-03\",\"amount\":1,\"bank_ref\":\"abc\",\"seq\":1}",
                                        "{\"booked_date\":\"2026-11-03\",\"amount\":-0.3,\"bank_ref\":\"wallet-eur|2026"
                                        "-11-03|-30|1\",\"seq\":2}",
                                        "{\"booked_date\":\"2026-11-03\",\"amount\":1,\"bank_ref\":"
                                        "\"0C5E7A101D2B4C3D9E4F5A6B7C8D9E0F\",\"seq\":3}")),
                          0),
                 "Statement 1 of wallet: 3 recorded, 0 already held, 0 refused.");
    CHECK(test, ref_is(1, "ba7816bf8f01cfea414140de5dae2223"));
    CHECK(test, ref_is(2, "2a67541771b7bf57690304382f0599f5"));
    CHECK(test, ref_is(3, "0c5e7a101d2b4c3d9e4f5a6b7c8d9e0f"));
}

CTEST_SUITE("booktool_lines",
            {"lines_are_recorded_held_and_refused_in_one_call", t_lines_are_recorded_held_and_refused_in_one_call},
            {"nothing_recorded_or_held_is_an_error", t_nothing_recorded_or_held_is_an_error},
            {"rejections_and_failures_of_a_line_are_worded", t_rejections_and_failures_of_a_line_are_worded},
            {"texts_stop_at_the_first_part_not_recorded", t_texts_stop_at_the_first_part_not_recorded},
            {"long_texts_are_cut_on_a_character_boundary", t_long_texts_are_cut_on_a_character_boundary},
            {"a_nightly_sum_keeps_its_night_and_rows", t_a_nightly_sum_keeps_its_night_and_rows},
            {"a_bank_ref_of_no_known_form_is_hashed", t_a_bank_ref_of_no_known_form_is_hashed})
