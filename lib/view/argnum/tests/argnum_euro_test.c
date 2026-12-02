#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argnum/tests/kit.h"

static const char money_text[] = "expected: give euro as a number from 0 to 1000000 with at most two decimals.";
static const char cash_text[] = "amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.";
static const char bank_text[] = "amount: give euro from 0.01 to 100000 with at most two decimals.";

static const args_field money_field = {.name = "expected", .missing = "expected: required.", .wrong = money_text,
                                       .low = 0, .high = 100000000};
static const args_field cash_field = {.name = "amount", .missing = "amount: required.", .wrong = cash_text, .low = 1,
                                      .high = 2000000};
static const args_field bank_field = {.name = "amount", .missing = "amount: required.", .wrong = bank_text, .low = 1,
                                      .high = 10000000};
static const args_field wide_field = {.name = "v", .wrong = "w", .low = 0, .high = INT64_MAX};

static void t_euro_7_reads_the_number_text_exactly_as_money_does(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"expected\":1450}", ARGS_GIVEN, "", 145000},       {"{\"expected\":1450.5}", ARGS_GIVEN, "", 145050},
        {"{\"expected\":1450.50}", ARGS_GIVEN, "", 145050},    {"{\"expected\":0.07}", ARGS_GIVEN, "", 7},
        {"{\"expected\":0}", ARGS_GIVEN, "", 0},               {"{\"expected\":1000000}", ARGS_GIVEN, "", 100000000},
        {"{\"expected\":1000000.00}", ARGS_GIVEN, "", 100000000}, {"{\"expected\":0.5}", ARGS_GIVEN, "", 50},
        {"{\"expected\":0.10}", ARGS_GIVEN, "", 10},           {"{}", ARGS_FAILED, "expected: required.", 0},
    };
    static const kit_amount_table table = {argnum_euro_7, &money_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_amount_rows(&table), "");
}

static void t_euro_7_refuses_what_money_refuses_with_one_text(ctest_t *test) {
    static const char *const refused[] = {"1450.505", "-1",   "-0",  "1e3",     "1.5E2", "1000000.01", "99999999999",
                                          "\"1450\"", "null", "true", "1.001",  "[1]",   "{}",         "12345678",
                                          "1.5e0",    "0.0e1", "-0.5", "1E+2",  "1e-2",  "1.000"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_7, &money_field, refused[index]), "");
    }
}

static void t_euro_7_takes_the_cash_range_from_the_field(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"amount\":0.01}", ARGS_GIVEN, "", 1},          {"{\"amount\":20000}", ARGS_GIVEN, "", 2000000},
        {"{\"amount\":45.5}", ARGS_GIVEN, "", 4550},       {"{\"amount\":0}", ARGS_FAILED, cash_text, 0},
        {"{\"amount\":0.00}", ARGS_FAILED, cash_text, 0},  {"{\"amount\":20000.01}", ARGS_FAILED, cash_text, 0},
        {"{\"amount\":\"5\"}", ARGS_FAILED, cash_text, 0}, {"{}", ARGS_FAILED, "amount: required.", 0},
    };
    static const kit_amount_table table = {argnum_euro_7, &cash_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_amount_rows(&table), "");
}

static void t_euro_9_reads_and_refuses_as_bank_does(ctest_t *test) {
    static const char *const refused[] = {"0", "0.001", "100000.01", "\"12\"", "-5", "1e2", "true", "null", "0.00"};
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &bank_field, "100000", 10000000), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &bank_field, "12", 1200), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &bank_field, "0.01", 1), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &bank_field, "99999.9", 9999990), "");
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_9, &bank_field, refused[index]), "");
    }
}

static void t_euro_7_and_euro_9_differ_on_eight_and_nine_unit_digits(ctest_t *test) {
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_7, &wide_field, "12345678"), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &wide_field, "12345678", 1234567800), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_7, &wide_field, "100000000.5"), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &wide_field, "100000000.5", 10000000050), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_7, &wide_field, "9999999.99", 999999999), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_9, &wide_field, "1000000000"), "");
}

CTEST_SUITE("argnum_euro",
            {"euro_7_reads_the_number_text_exactly_as_money_does", t_euro_7_reads_the_number_text_exactly_as_money_does},
            {"euro_7_refuses_what_money_refuses_with_one_text", t_euro_7_refuses_what_money_refuses_with_one_text},
            {"euro_7_takes_the_cash_range_from_the_field", t_euro_7_takes_the_cash_range_from_the_field},
            {"euro_9_reads_and_refuses_as_bank_does", t_euro_9_reads_and_refuses_as_bank_does},
            {"euro_7_and_euro_9_differ_on_eight_and_nine_unit_digits",
             t_euro_7_and_euro_9_differ_on_eight_and_nine_unit_digits})
