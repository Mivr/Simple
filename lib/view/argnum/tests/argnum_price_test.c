#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argnum/tests/kit.h"

enum { PRICE_MAX_CENTS = 100000, SPELLING_BYTES = 32 };

static const char eur_rule[] = "price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50";

static const args_field price_field = {.name = "price_eur", .wrong = eur_rule, .low = 0, .high = PRICE_MAX_CENTS};
static const args_field wide_field = {.name = "v", .wrong = "w", .low = 0, .high = INT64_MAX};

static void t_pos_price_reads_a_number_or_a_string_as_pos_does(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"price_eur\":6.5}", ARGS_GIVEN, "", 650},          {"{\"price_eur\":6}", ARGS_GIVEN, "", 600},
        {"{\"price_eur\":0.05}", ARGS_GIVEN, "", 5},           {"{\"price_eur\":1000}", ARGS_GIVEN, "", 100000},
        {"{\"price_eur\":1000.00}", ARGS_GIVEN, "", 100000},   {"{\"price_eur\":0}", ARGS_GIVEN, "", 0},
        {"{\"price_eur\":\"6.50\"}", ARGS_GIVEN, "", 650},     {"{\"price_eur\":\"6.5\"}", ARGS_GIVEN, "", 650},
        {"{\"price_eur\":\"12\"}", ARGS_GIVEN, "", 1200},      {"{\"price_eur\":\"0006.50\"}", ARGS_GIVEN, "", 650},
        {"{\"price_eur\":\"6\\u002e50\"}", ARGS_GIVEN, "", 650}, {"{\"price_eur\":\"0000\"}", ARGS_GIVEN, "", 0},
        {"{}", ARGS_ABSENT, "", 0},
    };
    static const kit_amount_table table = {argnum_pos_price, &price_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_amount_rows(&table), "");
}

static void t_pos_price_refuses_what_pos_refuses_with_one_text(ctest_t *test) {
    static const char *const refused[] = {
        "1000.01", "\"1000.01\"", "\"6,50\"", "6.505", "1e2",  "-1",        "\"-1\"",        "\"\"",      "\" 6.50\"",
        "\"6.\"",  "\".5\"",      "12345",    "6.5e0", "true", "null",      "[6]",           "\"6.50 EUR\"", "1001",
        "\"00006\"", "\"+6\"",    "\"6.5.0\"", "\"6.500\"", "\"6 \"", "\"1e2\"", "\"\\u0036\\u0000\"", "{}", "-0"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_STR(test, kit_amount_refuses(argnum_pos_price, &price_field, refused[index]), "");
    }
}

static void t_pos_price_reads_every_cent_from_zero_to_the_maximum(ctest_t *test) {
    char spelling[SPELLING_BYTES];
    size_t wrong = 0;
    for (int64_t cents = 0; cents <= PRICE_MAX_CENTS; cents++) {
        snprintf(spelling, sizeof spelling, "%lld.%02lld", (long long)(cents / 100), (long long)(cents % 100));
        if (kit_amount_reads(argnum_pos_price, &price_field, spelling, cents)[0] != '\0') wrong++;
        snprintf(spelling, sizeof spelling, "\"%lld.%02lld\"", (long long)(cents / 100), (long long)(cents % 100));
        if (kit_amount_reads(argnum_pos_price, &price_field, spelling, cents)[0] != '\0') wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_pos_price, &price_field, "1000.01"), "");
}

static void t_pos_price_and_euro_7_differ_on_strings_and_five_digits(ctest_t *test) {
    CHECK_EQ_STR(test, kit_amount_reads(argnum_pos_price, &wide_field, "\"6.50\"", 650), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_7, &wide_field, "\"6.50\""), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_7, &wide_field, "12345", 1234500), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_pos_price, &wide_field, "12345"), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_pos_price, &wide_field, "9999.99", 999999), "");
}

CTEST_SUITE("argnum_price",
            {"pos_price_reads_a_number_or_a_string_as_pos_does", t_pos_price_reads_a_number_or_a_string_as_pos_does},
            {"pos_price_refuses_what_pos_refuses_with_one_text", t_pos_price_refuses_what_pos_refuses_with_one_text},
            {"pos_price_reads_every_cent_from_zero_to_the_maximum", t_pos_price_reads_every_cent_from_zero_to_the_maximum},
            {"pos_price_and_euro_7_differ_on_strings_and_five_digits",
             t_pos_price_and_euro_7_differ_on_strings_and_five_digits})
