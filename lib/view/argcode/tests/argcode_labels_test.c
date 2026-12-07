#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argcode/tests/kit.h"

static const char account_text[] = "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.";
static const char device_text[] = "label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.";
static const char currency_text[] =
    "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.";

static const args_field account_field = {.name = "label", .missing = "label: required.", .wrong = account_text};
static const args_field device_field = {.name = "label", .wrong = device_text};
static const args_field currency_field = {.name = "currency", .missing = "currency: required.", .wrong = currency_text};

static void t_account_label_takes_1_to_20_starting_with_a_letter(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"label\":\"a\"}", ARGS_GIVEN, "", "a"},
        {"{\"label\":\"main\"}", ARGS_GIVEN, "", "main"},
        {"{\"label\":\"z-\"}", ARGS_GIVEN, "", "z-"},
        {"{\"label\":\"abcdefghij0123456-89\"}", ARGS_GIVEN, "", "abcdefghij0123456-89"},
        {"{\"label\":\"abcdefghij0123456-890\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"1main\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"-main\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"Main\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"maiN\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"ma_in\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"ma in\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"main \"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"m\\u00e9\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":\"\"}", ARGS_FAILED, account_text, NULL},
        {"{\"label\":1}", ARGS_FAILED, account_text, NULL},
        {"{}", ARGS_FAILED, "label: required.", NULL},
    };
    static const kit_table table = {argcode_account_label, &account_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_device_label_takes_1_to_16_starting_with_a_letter(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"label\":\"bar\"}", ARGS_GIVEN, "", "bar"},
        {"{\"label\":\"door-1-bar-2-xyz\"}", ARGS_GIVEN, "", "door-1-bar-2-xyz"},
        {"{\"label\":\"door-1-bar-2-xyzw\"}", ARGS_FAILED, device_text, NULL},
        {"{\"label\":\"9bar\"}", ARGS_FAILED, device_text, NULL},
        {"{\"label\":\"Bar\"}", ARGS_FAILED, device_text, NULL},
        {"{\"label\":\"\"}", ARGS_FAILED, device_text, NULL},
        {"{\"label\":null}", ARGS_FAILED, device_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    static const kit_table table = {argcode_device_label, &device_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_the_two_labels_differ_only_in_length(ctest_t *test) {
    static const char seventeen[] = "{\"label\":\"abcdefghijklmnopq\"}";
    core_str_t value = {NULL, 0};
    CHECK_EQ_U64(test, argcode_account_label(argcode_kit_open(seventeen), &account_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_device_label(argcode_kit_open(seventeen), &device_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, argcode_kit_text(), device_text);
}

static void t_currency_takes_one_of_thirteen_upper_case_codes(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"currency\":\"EUR\"}", ARGS_GIVEN, "", "EUR"}, {"{\"currency\":\"BGN\"}", ARGS_GIVEN, "", "BGN"},
        {"{\"currency\":\"USD\"}", ARGS_GIVEN, "", "USD"}, {"{\"currency\":\"GBP\"}", ARGS_GIVEN, "", "GBP"},
        {"{\"currency\":\"CHF\"}", ARGS_GIVEN, "", "CHF"}, {"{\"currency\":\"RON\"}", ARGS_GIVEN, "", "RON"},
        {"{\"currency\":\"PLN\"}", ARGS_GIVEN, "", "PLN"}, {"{\"currency\":\"CZK\"}", ARGS_GIVEN, "", "CZK"},
        {"{\"currency\":\"HUF\"}", ARGS_GIVEN, "", "HUF"}, {"{\"currency\":\"SEK\"}", ARGS_GIVEN, "", "SEK"},
        {"{\"currency\":\"DKK\"}", ARGS_GIVEN, "", "DKK"}, {"{\"currency\":\"NOK\"}", ARGS_GIVEN, "", "NOK"},
        {"{\"currency\":\"TRY\"}", ARGS_GIVEN, "", "TRY"},
        {"{\"currency\":\"eur\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":\"Eur\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":\" EUR\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":\"EURO\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":\"EU\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":\"JPY\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":\"\"}", ARGS_FAILED, currency_text, NULL},
        {"{\"currency\":978}", ARGS_FAILED, currency_text, NULL},
        {"{}", ARGS_FAILED, "currency: required.", NULL},
    };
    static const kit_table table = {argcode_currency, &currency_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

CTEST_SUITE("argcode_labels",
            {"account_label_takes_1_to_20_starting_with_a_letter", t_account_label_takes_1_to_20_starting_with_a_letter},
            {"device_label_takes_1_to_16_starting_with_a_letter", t_device_label_takes_1_to_16_starting_with_a_letter},
            {"the_two_labels_differ_only_in_length", t_the_two_labels_differ_only_in_length},
            {"currency_takes_one_of_thirteen_upper_case_codes", t_currency_takes_one_of_thirteen_upper_case_codes})
