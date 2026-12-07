#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char language_bad[] = "language: two lowercase letters such as en";
static const char drive_bad[] = "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.";

static const args_field language_field = {.name = "language", .wrong = language_bad};
static const args_field drive_field = {.name = "drive_file_id", .missing = "drive_file_id: required.",
                                       .wrong = drive_bad};

static void t_language_is_two_lower_case_ascii_letters(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"language\":\"bg\"}", ARGS_GIVEN, "", "bg", 0},     {"{\"language\":\"za\"}", ARGS_GIVEN, "", "za", 0},
        {"{\"language\":\"EN\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":\"e\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":\"eng\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":\" en\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":\"\\u00e9\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":\"e{\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":\"\"}", ARGS_FAILED, language_bad, NULL, 0},
        {"{\"language\":null}", ARGS_FAILED, language_bad, NULL, 0},
        {"{}", ARGS_ABSENT, "", NULL, 0},
    };
    static const kit_table table = {argtext_language, &language_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_drive_id_is_1_to_64_letters_digits_dash_or_underscore(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"drive_file_id\":\"1aZ-_9\"}", ARGS_GIVEN, "", "1aZ-_9", 0},
        {"{\"drive_file_id\":\"_\"}", ARGS_GIVEN, "", "_", 0},
        {"{\"drive_file_id\":\"a b\"}", ARGS_FAILED, drive_bad, NULL, 0},
        {"{\"drive_file_id\":\"a.b\"}", ARGS_FAILED, drive_bad, NULL, 0},
        {"{\"drive_file_id\":\"a/b\"}", ARGS_FAILED, drive_bad, NULL, 0},
        {"{\"drive_file_id\":\"\\u0430\"}", ARGS_FAILED, drive_bad, NULL, 0},
        {"{\"drive_file_id\":\"\"}", ARGS_FAILED, drive_bad, NULL, 0},
        {"{\"drive_file_id\":64}", ARGS_FAILED, drive_bad, NULL, 0},
        {"{}", ARGS_FAILED, "drive_file_id: required.", NULL, 0},
    };
    static const kit_table table = {argtext_drive_id, &drive_field, rows, sizeof rows / sizeof rows[0]};
    core_str_t value = {NULL, 0};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
    CHECK_EQ_U64(test, argtext_drive_id(argtext_kit_open(kit_filled("drive_file_id", 'Q', 64)), &drive_field, &value),
                 ARGS_GIVEN);
    CHECK_EQ_U64(test, value.len, 64);
    CHECK_EQ_U64(test, argtext_drive_id(argtext_kit_open(kit_filled("drive_file_id", 'Q', 65)), &drive_field, &value),
                 ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), drive_bad);
}

CTEST_SUITE("argtext_tags", {"language_is_two_lower_case_ascii_letters", t_language_is_two_lower_case_ascii_letters},
            {"drive_id_is_1_to_64_letters_digits_dash_or_underscore",
             t_drive_id_is_1_to_64_letters_digits_dash_or_underscore})
