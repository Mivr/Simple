#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argcode/tests/kit.h"

static const char checked_text[] = "eik: give 9 or 13 digits of a valid EIK.";
static const char shape_text[] = "supplier_eik: give 9 or 13 digits.";

static const args_field checked_field = {.name = "eik", .missing = "eik: required.", .wrong = checked_text};
static const args_field reading_field = {.name = "supplier_eik", .wrong = shape_text, .low = 1};
static const args_field correction_field = {.name = "supplier_eik", .wrong = shape_text, .low = 0};

static const kit_row checked_rows[] = {
    {"{\"eik\":\"526018156\"}", ARGS_GIVEN, "", "526018156"},
    {"{\"eik\":\"471049740\"}", ARGS_GIVEN, "", "471049740"},
    {"{\"eik\":\"330766618\"}", ARGS_GIVEN, "", "330766618"},
    {"{\"eik\":\"570293430\"}", ARGS_GIVEN, "", "570293430"},
    {"{\"eik\":\"5260181569085\"}", ARGS_GIVEN, "", "5260181569085"},
    {"{\"eik\":\"3016613178600\"}", ARGS_GIVEN, "", "3016613178600"},
    {"{\"eik\":\"1746814503847\"}", ARGS_GIVEN, "", "1746814503847"},
    {"{\"eik\":\"9559729759260\"}", ARGS_GIVEN, "", "9559729759260"},
    {"{\"eik\":\"526018157\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"330766619\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"570293431\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"5260181569086\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"1746814503848\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"9559729759261\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"5260181569\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"52601815690\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"526018156908\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"52601815690855\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"52601815\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\" 526018156\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"526 018 156\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"BG526018156\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"52601815a\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":\"\"}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":526018156}", ARGS_FAILED, checked_text, NULL},
    {"{\"eik\":null}", ARGS_FAILED, checked_text, NULL},
    {"{}", ARGS_FAILED, "eik: required.", NULL},
};

static const kit_table checked_table = {argcode_eik_checked, &checked_field, checked_rows,
                                        sizeof checked_rows / sizeof checked_rows[0]};

static void t_eik_checked_takes_9_or_13_digits_with_both_check_digit_rounds(ctest_t *test) {
    CHECK_EQ_STR(test, argcode_kit_rows(&checked_table), "");
}

static void t_eik_valid_agrees_with_eik_checked_on_every_row(ctest_t *test) {
    CHECK_EQ_STR(test, kit_agree(&checked_table, argcode_eik_valid, KIT_PLAIN), "");
    CHECK(test, !argcode_eik_valid((core_str_t){NULL, 9}));
    CHECK(test, !argcode_eik_valid((core_str_t){"526018156", 0}));
}

static void t_eik_shape_takes_9_or_13_digits_without_spaces(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"supplier_eik\":\"526018157\"}", ARGS_GIVEN, "", "526018157"},
        {"{\"supplier_eik\":\"526 018 156\"}", ARGS_GIVEN, "", "526018156"},
        {"{\"supplier_eik\":\"  1234567890123  \"}", ARGS_GIVEN, "", "1234567890123"},
        {"{\"supplier_eik\":\"000000000\"}", ARGS_GIVEN, "", "000000000"},
        {"{\"supplier_eik\":\"12345678\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"1234567890\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"12345678901234\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"12345678a\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"BG123456789\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"123\\t456789\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"12345678\\uff19\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":\"\"}", ARGS_FAILED, shape_text, NULL},
        {"{\"supplier_eik\":123456789}", ARGS_FAILED, shape_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    static const kit_table table = {argcode_eik_shape, &reading_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_eik_shape_with_low_0_takes_an_empty_code_as_a_clear(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"supplier_eik\":\"\"}", ARGS_GIVEN, "", ""},
        {"{\"supplier_eik\":\"  \"}", ARGS_GIVEN, "", ""},
        {"{\"supplier_eik\":\"1\"}", ARGS_FAILED, shape_text, NULL},
    };
    static const kit_table table = {argcode_eik_shape, &correction_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_the_two_eik_readers_differ_on_check_digits_and_spaces(ctest_t *test) {
    static const char bad_check[] = "{\"eik\":\"526018157\",\"supplier_eik\":\"526018157\"}";
    static const char spaced[] = "{\"eik\":\"526 018 156\",\"supplier_eik\":\"526 018 156\"}";
    core_str_t value = {NULL, 0};
    CHECK_EQ_U64(test, argcode_eik_checked(argcode_kit_open(bad_check), &checked_field, &value), ARGS_FAILED);
    CHECK_EQ_U64(test, argcode_eik_shape(argcode_kit_open(bad_check), &reading_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_eik_checked(argcode_kit_open(spaced), &checked_field, &value), ARGS_FAILED);
    CHECK_EQ_U64(test, argcode_eik_shape(argcode_kit_open(spaced), &reading_field, &value), ARGS_GIVEN);
    CHECK_EQ_MEM(test, value.ptr, value.len, "526018156", 9);
}

CTEST_SUITE("argcode_eik",
            {"eik_checked_takes_9_or_13_digits_with_both_check_digit_rounds",
             t_eik_checked_takes_9_or_13_digits_with_both_check_digit_rounds},
            {"eik_valid_agrees_with_eik_checked_on_every_row", t_eik_valid_agrees_with_eik_checked_on_every_row},
            {"eik_shape_takes_9_or_13_digits_without_spaces", t_eik_shape_takes_9_or_13_digits_without_spaces},
            {"eik_shape_with_low_0_takes_an_empty_code_as_a_clear",
             t_eik_shape_with_low_0_takes_an_empty_code_as_a_clear},
            {"the_two_eik_readers_differ_on_check_digits_and_spaces",
             t_the_two_eik_readers_differ_on_check_digits_and_spaces})
