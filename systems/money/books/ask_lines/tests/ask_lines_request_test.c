#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"

enum { ARGS_BYTES = 2048, LONG_TEXT = 200, NAME_ASCII = 139 };

static char built[ARGS_BYTES];
static char long_text[LONG_TEXT + 1];
static books_line_put lines[3];

static const char typed[] =
    "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":12.5,"
    "\"line_count\":1}";
static const char from_file[] =
    "{\"account\":\"1\",\"from_date\":\"2026-10-01\",\"to_date\":\"2026-10-31\",\"opening\":-3.5,\"closing\":0,"
    "\"line_count\":0,\"md5\":\"00112233445566778899AABBCCDDEEFF\",\"file_id\":2,\"source_file_id\":2}";
static const uint8_t parsed_md5[BOOKS_CHECKSUM_BYTES] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                                         0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

static bool world(void) {
    bench_account_seed pay = {"pay-old", "LT123500010001234567", BOOKS_ACCOUNT_PAYMENT_INSTITUTION, 0, BENCH_EUR,
                              ask_lines_bench_day("2025-03-01")};
    bench_account_seed leva = {"leva", NULL, BOOKS_ACCOUNT_BANK, 0, BENCH_BGN, ask_lines_bench_day("2026-01-01")};
    if (!ask_lines_bench_start() || ask_lines_bench_account(&pay) != 1 || ask_lines_bench_account(&leva) != 2) return false;
    ask_lines_bench_files(5);
    return ask_lines_bench_statement(1, "2026-11-01", "2026-11-30") == 1;
}

static books_set_account account_request(uint8_t account, uint8_t given, const char *label) {
    books_set_account request;
    memset(&request, 0, sizeof request);
    request.account = account;
    request.given = given;
    if (label == NULL) return request;
    request.label_len = (uint8_t)strlen(label);
    memcpy(request.label, label, request.label_len);
    return request;
}

static void t_an_account_is_added_with_its_currency_and_iban(ctest_t *test) {
    books_set_account request = account_request(0, BOOKS_ACCOUNT_GIVEN_ALL, "leva-bank");
    CHECK(test, world());
    request.kind = BOOKS_ACCOUNT_BANK;
    request.currency = BENCH_BGN;
    request.opened_day = ask_lines_bench_day("2024-01-15");
    request.iban_len = 22;
    memcpy(request.iban, "BG80BNBG96611020345678", 22);
    CHECK(test, bench_sends_account("{\"label\":\"leva-bank\",\"kind\":\"bank\",\"currency\":\"BGN\",\"iban\":"
                                    "\"bg80 bnbg 9661 1020 3456 78\",\"opened_date\":\"2024-01-15\",\"closed_date\":\"\"}",
                                    &request));
    request = account_request(0, BOOKS_ACCOUNT_GIVEN_ALL, "cash-box");
    request.kind = BOOKS_ACCOUNT_OTHER;
    request.currency = BENCH_USD;
    request.opened_day = ask_lines_bench_day("2024-01-15");
    request.closed_day = ask_lines_bench_day("2026-06-30");
    CHECK(test, bench_sends_account("{\"label\":\"cash-box\",\"kind\":\"other\",\"currency\":\"USD\","
                                    "\"opened_date\":\"2024-01-15\",\"closed_date\":\"2026-06-30\"}",
                                    &request));
}

static void t_a_change_keeps_what_is_not_given(ctest_t *test) {
    books_set_account request = account_request(1, BOOKS_ACCOUNT_GIVEN_LABEL, "pay-main");
    CHECK(test, world());
    CHECK(test, bench_sends_account("{\"account\":\"1\",\"label\":\"pay-main\",\"kind\":\"payment_institution\","
                                    "\"iban\":\"lt12 3500 0100 0123 4567\"}",
                                    &request));
    request = account_request(1, BOOKS_ACCOUNT_GIVEN_CLOSED, NULL);
    request.closed_day = ask_lines_bench_day("2026-11-30");
    CHECK(test, bench_sends_account("{\"account\":\"pay-old\",\"closed_date\":\"2026-11-30\"}", &request));
    request.closed_day = 0;
    CHECK(test, bench_sends_account("{\"account\":\"pay-old\",\"closed_date\":\"\"}", &request));
}

static void t_the_same_values_again_change_nothing(ctest_t *test) {
    books_set_account request =
        account_request(1, BOOKS_ACCOUNT_GIVEN_LABEL | BOOKS_ACCOUNT_GIVEN_OPENED, "pay-old");
    CHECK(test, world());
    request.opened_day = ask_lines_bench_day("2025-03-01");
    CHECK(test, bench_sends_account("{\"account\":\"pay-old\",\"label\":\"pay-old\",\"opened_date\":\"2025-03-01\"}",
                                    &request));
}

static books_submit_statement statement_request(uint8_t account, const char *from, const char *until) {
    books_submit_statement request;
    memset(&request, 0, sizeof request);
    request.account = account;
    request.from_day = ask_lines_bench_day(from);
    request.to_day = ask_lines_bench_day(until);
    return request;
}

static void t_a_typed_and_a_parsed_statement_are_recorded(ctest_t *test) {
    books_submit_statement request = statement_request(1, "2026-11-01", "2026-11-30");
    CHECK(test, world());
    request.source = BOOKS_STATEMENT_TYPED;
    request.closing_cents = 1250;
    request.n_lines = 1;
    CHECK(test, bench_sends_statement(typed, &request));
    request = statement_request(1, "2026-10-01", "2026-10-31");
    request.source = BOOKS_STATEMENT_FILE;
    request.opening_cents = -350;
    request.file = 2;
    memcpy(request.checksum, parsed_md5, sizeof parsed_md5);
    CHECK(test, bench_sends_statement(from_file, &request));
}

static void t_a_source_file_and_a_foreign_currency_are_kept(ctest_t *test) {
    books_submit_statement request = statement_request(2, "2026-11-01", "2026-11-30");
    static const uint8_t reversed[BOOKS_CHECKSUM_BYTES] = {0xFF, 0xEE, 0xDD, 0xCC, 0xBB, 0xAA, 0x99, 0x88,
                                                           0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x00};
    CHECK(test, world());
    request.source = BOOKS_STATEMENT_FILE;
    request.opening_cents = 48075;
    request.closing_cents = 10000000000;
    request.n_lines = 40;
    request.source_file = 3;
    memcpy(request.checksum, reversed, sizeof reversed);
    CHECK(test, bench_sends_statement("{\"account\":\"leva\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\","
                                      "\"opening\":480.75,\"closing\":100000000,\"line_count\":40,\"md5\":"
                                      "\"ffeeddccbbaa99887766554433221100\",\"entered\":\"file\",\"source_file_id\":3}",
                                      &request));
}

static void t_a_file_is_attached_also_in_a_closed_month(ctest_t *test) {
    books_submit_statement request;
    memset(&request, 0, sizeof request);
    CHECK(test, world());
    request.statement = 1;
    request.account = 1;
    request.file = 4;
    CHECK(test, bench_sends_statement("{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":4}", &request));
}

static void t_four_hundred_days_are_the_longest_statement(ctest_t *test) {
    books_submit_statement request = statement_request(1, "2025-03-01", "2026-04-04");
    CHECK(test, world());
    request.source = BOOKS_STATEMENT_TYPED;
    CHECK(test, bench_sends_statement("{\"account\":\"pay-old\",\"from_date\":\"2025-03-01\",\"to_date\":\"2026-04-04\","
                                      "\"opening\":0,\"closing\":0,\"line_count\":0}",
                                      &request));
}

static books_line_put line_with_ref(const char *booked, int64_t amount_cents, uint16_t seq, const char *ref) {
    books_line_put line = ask_lines_bench_line(booked, amount_cents, seq);
    (void)bankbook_ref_from_text(core_str_from_cstr(ref), line.bank_ref);
    return line;
}

static uint8_t kind_named(const char *name) {
    uint8_t kind = 0;
    (void)bankbook_kind_from_name(core_str_from_cstr(name), &kind);
    return kind;
}

static void put_text(char *room, uint8_t *length, const char *text) {
    *length = (uint8_t)strlen(text);
    memcpy(room, text, *length);
}

static void t_lines_are_recorded_held_and_refused_in_one_call(ctest_t *test) {
    books_submit_lines batch = {.statement = 1, .line_count = 3};
    lines[0] = line_with_ref("2026-11-04", 500, 2, "1002");
    lines[1] = line_with_ref("2026-11-03", 400, 1, "1001");
    lines[2] = line_with_ref("2026-12-02", 100, 3, "1003");
    CHECK(test, world());
    lines[1].kind = kind_named("transfer_in");
    lines[1].balance_cents = 400;
    lines[1].subtype = 3;
    put_text(lines[1].name, &lines[1].name_len, "Вера Иванова");
    put_text(lines[1].reference, &lines[1].reference_len, "Rent share");
    put_text(lines[1].party_account, &lines[1].party_account_len, "BG80BNBG96611020345678");
    CHECK(test, bench_sends_lines(
                    "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-04\",\"amount\":5.00,\"bank_ref\":\"1002\","
                    "\"seq\":2},{\"booked_date\":\"2026-11-03\",\"amount\":4.00,\"bank_ref\":\"1001\",\"seq\":1,\"kind\":"
                    "\"transfer_in\",\"name\":\"Вера Иванова\",\"reference\":\"Rent share\",\"party_account\":\"bg80 "
                    "bnbg 9661 1020 3456 78\",\"balance_after\":4,\"subtype\":3},{\"booked_date\":\"2026-12-02\","
                    "\"amount\":1.00,\"bank_ref\":\"1003\",\"seq\":3}]}",
                    &batch, lines));
}

static void t_long_texts_are_cut_on_a_character_boundary(ctest_t *test) {
    books_submit_lines batch = {.statement = 1, .line_count = 1};
    books_line_put line = line_with_ref("2026-11-03", 200, 1, "9");
    CHECK(test, world());
    memset(long_text, 'r', LONG_TEXT);
    long_text[LONG_TEXT] = 0;
    snprintf(built, sizeof built,
             "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"9\",\"seq\":1,"
             "\"name\":\"%.*s\xc3\xa9\",\"reference\":\"%s\"}]}",
             NAME_ASCII, long_text, long_text);
    line.name_len = NAME_ASCII;
    memset(line.name, 'r', NAME_ASCII);
    line.reference_len = BOOKS_REFERENCE_MAX;
    memset(line.reference, 'r', BOOKS_REFERENCE_MAX);
    line.flags = BOOKS_LINE_NAME_CUT | BOOKS_LINE_REFERENCE_CUT;
    CHECK(test, bench_sends_lines(built, &batch, &line));
}

static void ref_of_hex(const char *hex, uint8_t *ref) {
    for (size_t place = 0; place < BOOKS_REF_BYTES; place++) {
        unsigned value = 0;
        (void)sscanf(hex + 2u * place, "%2x", &value);
        ref[place] = (uint8_t)value;
    }
}

static void t_a_nightly_sum_keeps_its_night_and_rows(ctest_t *test) {
    books_submit_lines batch = {.statement = 1, .line_count = 3};
    lines[0] = ask_lines_bench_line("2026-11-06", 200, 1);
    lines[1] = line_with_ref("2026-11-06", 100, 2, "21");
    lines[2] = line_with_ref("2026-11-06", 100, 3, "22");
    static const char nightly[] = "{\"booked_date\":\"2026-11-06\",\"amount\":2,\"bank_ref\":\"agg|wallet|2026-11-05|0\","
                                  "\"seq\":1,\"rows\":12,\"night\":\"2026-11-05\",\"kind\":\"card_settlement\"}";
    CHECK(test, world());
    snprintf(built, sizeof built, "{\"statement_id\":1,\"lines\":[%s,%s,%s]}", nightly,
             "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"21\",\"seq\":2,\"value_date\":\"2026-11-06\"}",
             "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"22\",\"seq\":3,\"night\":null}");
    CHECK(test, ask_lines_bench_refused(ASK_LINES_TOOL_SUBMIT_LINES, built,
                              "lines[2].night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"));
    snprintf(built, sizeof built, "{\"statement_id\":1,\"lines\":[%s,%s,%s]}", nightly,
             "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"21\",\"seq\":2,\"value_date\":\"2026-11-06\"}",
             "{\"booked_date\":\"2026-11-06\",\"amount\":1,\"bank_ref\":\"22\",\"seq\":3,\"value_date\":\"2026-11-09\"}");
    lines[0].flags = BOOKS_LINE_AGGREGATE;
    lines[0].rows = 12;
    lines[0].value_day = ask_lines_bench_day("2026-11-05");
    lines[0].kind = kind_named("card_settlement");
    ref_of_hex("eb222c8afa666fe0c6a789a47a78bee8", lines[0].bank_ref);
    lines[2].value_day = ask_lines_bench_day("2026-11-09");
    CHECK(test, bench_sends_lines(built, &batch, lines));
}

static void t_a_bank_ref_of_no_known_form_is_hashed(ctest_t *test) {
    books_submit_lines batch = {.statement = 1, .line_count = 3};
    lines[0] = ask_lines_bench_line("2026-11-03", 100, 1);
    lines[1] = ask_lines_bench_line("2026-11-03", -30, 2);
    lines[2] = ask_lines_bench_line("2026-11-03", 100, 3);
    CHECK(test, world());
    ref_of_hex("ba7816bf8f01cfea414140de5dae2223", lines[0].bank_ref);
    ref_of_hex("2a67541771b7bf57690304382f0599f5", lines[1].bank_ref);
    ref_of_hex("0c5e7a101d2b4c3d9e4f5a6b7c8d9e0f", lines[2].bank_ref);
    CHECK(test, bench_sends_lines("{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":1,"
                                  "\"bank_ref\":\"abc\",\"seq\":1},{\"booked_date\":\"2026-11-03\",\"amount\":-0.3,"
                                  "\"bank_ref\":\"wallet-eur|2026-11-03|-30|1\",\"seq\":2},{\"booked_date\":\"2026-11-03\","
                                  "\"amount\":1,\"bank_ref\":\"0C5E7A101D2B4C3D9E4F5A6B7C8D9E0F\",\"seq\":3}]}",
                                  &batch, lines));
}

static void t_the_batch_carries_the_account_given(ctest_t *test) {
    books_submit_lines batch = {.statement = 1, .account = 1, .line_count = 1};
    books_line_put line = line_with_ref("2026-11-03", 150, 1, "77");
    CHECK(test, world());
    CHECK(test, bench_sends_lines("{\"account\":\"pay-old\",\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\","
                                  "\"amount\":1.5,\"bank_ref\":\"77\",\"seq\":1}]}",
                                  &batch, &line));
}

CTEST_SUITE("ask_lines_request",
            {"an_account_is_added_with_its_currency_and_iban", t_an_account_is_added_with_its_currency_and_iban},
            {"a_change_keeps_what_is_not_given", t_a_change_keeps_what_is_not_given},
            {"the_same_values_again_change_nothing", t_the_same_values_again_change_nothing},
            {"a_typed_and_a_parsed_statement_are_recorded", t_a_typed_and_a_parsed_statement_are_recorded},
            {"a_source_file_and_a_foreign_currency_are_kept", t_a_source_file_and_a_foreign_currency_are_kept},
            {"a_file_is_attached_also_in_a_closed_month", t_a_file_is_attached_also_in_a_closed_month},
            {"four_hundred_days_are_the_longest_statement", t_four_hundred_days_are_the_longest_statement},
            {"lines_are_recorded_held_and_refused_in_one_call", t_lines_are_recorded_held_and_refused_in_one_call},
            {"long_texts_are_cut_on_a_character_boundary", t_long_texts_are_cut_on_a_character_boundary},
            {"a_nightly_sum_keeps_its_night_and_rows", t_a_nightly_sum_keeps_its_night_and_rows},
            {"a_bank_ref_of_no_known_form_is_hashed", t_a_bank_ref_of_no_known_form_is_hashed},
            {"the_batch_carries_the_account_given", t_the_batch_carries_the_account_given})
