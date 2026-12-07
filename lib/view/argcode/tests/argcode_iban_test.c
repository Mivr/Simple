#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argcode/tests/kit.h"

static const char bank_text[] =
    "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.";
static const char books_text[] = "iban: give 15 to 34 letters and digits; spaces are removed.";
static const char party_text[] = "lines[0].party_account: give 1 to 34 letters and digits; spaces are removed.";

static const args_field checked_field = {.name = "iban", .missing = "iban: required.", .wrong = bank_text};
static const args_field reading_field = {.name = "iban", .wrong = bank_text, .low = 1};
static const args_field correction_field = {.name = "iban", .wrong = bank_text, .low = 0};
static const args_field books_field = {.name = "iban", .wrong = books_text, .low = 15, .high = 34};
static const args_field party_field = {.name = "party_account", .wrong = party_text, .low = 1, .high = 34};

static const kit_row checked_rows[] = {
    {"{\"iban\":\"DE89370400440532013000\"}", ARGS_GIVEN, "", "DE89370400440532013000"},
    {"{\"iban\":\"de89 3704 0044 0532 0130 00\"}", ARGS_GIVEN, "", "DE89370400440532013000"},
    {"{\"iban\":\"   GB29 NWBK 6016 1331 9268 19   \"}", ARGS_GIVEN, "", "GB29NWBK60161331926819"},
    {"{\"iban\":\"NO9386011117947\"}", ARGS_GIVEN, "", "NO9386011117947"},
    {"{\"iban\":\"XK4712345678901\"}", ARGS_GIVEN, "", "XK4712345678901"},
    {"{\"iban\":\"QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123\"}", ARGS_GIVEN, "", "QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"},
    {"{\"iban\":\"qz84abcdefghijklmnopqrstuvwxyz0123\"}", ARGS_GIVEN, "", "QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"},
    {"{\"iban\":\"QQ40 9999 9999 9999 9999 9999 9999 9999 99\"}", ARGS_GIVEN, "", "QQ40999999999999999999999999999999"},
    {"{\"iban\":\"DE88370400440532013000\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"DE98370400440532013000\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"NO938601111794\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ01234\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"QZ84 ABCDEFGHIJKLMNOPQRSTUVWXYZ0123 4\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"DE89\\t370400440532013000\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"DE89\\u00a0370400440532013000\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"DE89-3704-0044-0532-0130-00\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"1E89370400440532013000\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"DEX9370400440532013000\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"\"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":\"   \"}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":89370400440532013000}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":null}", ARGS_FAILED, bank_text, NULL},
    {"{\"iban\":[\"DE89370400440532013000\"]}", ARGS_FAILED, bank_text, NULL},
    {"{}", ARGS_FAILED, "iban: required.", NULL},
};

static const kit_table checked_table = {argcode_iban_checked, &checked_field, checked_rows,
                                        sizeof checked_rows / sizeof checked_rows[0]};

static void t_iban_checked_takes_a_valid_iban_without_spaces_and_upper_cased(ctest_t *test) {
    CHECK_EQ_STR(test, argcode_kit_rows(&checked_table), "");
}

static void t_iban_valid_agrees_with_iban_checked_on_every_row(ctest_t *test) {
    CHECK_EQ_STR(test, kit_agree(&checked_table, argcode_iban_valid, KIT_COMPACTED), "");
    CHECK(test, argcode_iban_valid(core_str_from_cstr("DE89370400440532013000")));
    CHECK(test, !argcode_iban_valid(core_str_from_cstr("de89370400440532013000")));
    CHECK(test, !argcode_iban_valid(core_str_from_cstr("DE89 3704 0044 0532 0130 00")));
    CHECK(test, !argcode_iban_valid((core_str_t){NULL, 22}));
}

static void t_iban_shape_takes_any_check_digits(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"iban\":\"DE88370400440532013000\"}", ARGS_GIVEN, "", "DE88370400440532013000"},
        {"{\"iban\":\"de00 3704 0044 0532 0130 00\"}", ARGS_GIVEN, "", "DE00370400440532013000"},
        {"{\"iban\":\"AB12CDEFGHIJKLM\"}", ARGS_GIVEN, "", "AB12CDEFGHIJKLM"},
        {"{\"iban\":\"AB12CDEFGHIJKL\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":\"QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ01234\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":\"A1B2CDEFGHIJKLMN\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":\"AB1CDEFGHIJKLMNO\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":\"AB12CDEFGHIJKL_N\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":\"\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":\"  \"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":12}", ARGS_FAILED, bank_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    static const kit_table table = {argcode_iban_shape, &reading_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_iban_shape_with_low_0_takes_an_empty_code_as_a_clear(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"iban\":\"\"}", ARGS_GIVEN, "", ""},
        {"{\"iban\":\"     \"}", ARGS_GIVEN, "", ""},
        {"{\"iban\":\"de89370400440532013000\"}", ARGS_GIVEN, "", "DE89370400440532013000"},
        {"{\"iban\":\"\\t\"}", ARGS_FAILED, bank_text, NULL},
        {"{\"iban\":null}", ARGS_FAILED, bank_text, NULL},
    };
    static const kit_table table = {argcode_iban_shape, &correction_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_compact_account_takes_15_to_34_letters_and_digits_for_an_iban(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"iban\":\"DE88370400440532013000\"}", ARGS_GIVEN, "", "DE88370400440532013000"},
        {"{\"iban\":\"123456789012345\"}", ARGS_GIVEN, "", "123456789012345"},
        {"{\"iban\":\"abc def ghi jkl mno\"}", ARGS_GIVEN, "", "ABCDEFGHIJKLMNO"},
        {"{\"iban\":\"123456789012345                           \"}", ARGS_GIVEN, "", "123456789012345"},
        {"{\"iban\":\"123456789012345                            \"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":\"QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123        \"}", ARGS_GIVEN, "", "QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"},
        {"{\"iban\":\"QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ01234\"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":\"12345678901234\"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":\"DE89-370400440532013000\"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":\"DE89\\t370400440532013000\"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":\"DE89370400440532013\\u00e9\"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":\"\"}", ARGS_FAILED, books_text, NULL},
        {"{\"iban\":123456789012345}", ARGS_FAILED, books_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    static const kit_table table = {argcode_compact_account, &books_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_compact_account_takes_1_to_34_for_a_party_account(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"party_account\":\"a\"}", ARGS_GIVEN, "", "A"},
        {"{\"party_account\":\" 7 \"}", ARGS_GIVEN, "", "7"},
        {"{\"party_account\":\"Z\"}", ARGS_GIVEN, "", "Z"},
        {"{\"party_account\":\"\"}", ARGS_FAILED, party_text, NULL},
        {"{\"party_account\":\"   \"}", ARGS_FAILED, party_text, NULL},
        {"{\"party_account\":\"a/b\"}", ARGS_FAILED, party_text, NULL},
        {"{\"party_account\":7}", ARGS_FAILED, party_text, NULL},
    };
    static const kit_table table = {argcode_compact_account, &party_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_the_three_iban_readers_differ_where_todays_copies_differ(ctest_t *test) {
    static const char bad_check[] = "{\"iban\":\"DE88370400440532013000\"}";
    static const char no_country[] = "{\"iban\":\"12345678901234567\"}";
    static const char long_raw[] = "{\"iban\":\"DE89 3704 0044 0532 0130 00                     \"}";
    core_str_t value = {NULL, 0};
    CHECK_EQ_U64(test, argcode_iban_checked(argcode_kit_open(bad_check), &checked_field, &value), ARGS_FAILED);
    CHECK_EQ_U64(test, argcode_iban_shape(argcode_kit_open(bad_check), &reading_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_compact_account(argcode_kit_open(bad_check), &books_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_iban_checked(argcode_kit_open(no_country), &checked_field, &value), ARGS_FAILED);
    CHECK_EQ_U64(test, argcode_iban_shape(argcode_kit_open(no_country), &reading_field, &value), ARGS_FAILED);
    CHECK_EQ_U64(test, argcode_compact_account(argcode_kit_open(no_country), &books_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_iban_checked(argcode_kit_open(long_raw), &checked_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_iban_shape(argcode_kit_open(long_raw), &reading_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_compact_account(argcode_kit_open(long_raw), &books_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, argcode_kit_text(), books_text);
}

CTEST_SUITE("argcode_iban",
            {"iban_checked_takes_a_valid_iban_without_spaces_and_upper_cased",
             t_iban_checked_takes_a_valid_iban_without_spaces_and_upper_cased},
            {"iban_valid_agrees_with_iban_checked_on_every_row", t_iban_valid_agrees_with_iban_checked_on_every_row},
            {"iban_shape_takes_any_check_digits", t_iban_shape_takes_any_check_digits},
            {"iban_shape_with_low_0_takes_an_empty_code_as_a_clear",
             t_iban_shape_with_low_0_takes_an_empty_code_as_a_clear},
            {"compact_account_takes_15_to_34_letters_and_digits_for_an_iban",
             t_compact_account_takes_15_to_34_letters_and_digits_for_an_iban},
            {"compact_account_takes_1_to_34_for_a_party_account", t_compact_account_takes_1_to_34_for_a_party_account},
            {"the_three_iban_readers_differ_where_todays_copies_differ",
             t_the_three_iban_readers_differ_where_todays_copies_differ})
