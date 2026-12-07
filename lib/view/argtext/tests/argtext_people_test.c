#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char name_length[] = "name must be 1 to 64 bytes (about 32 Cyrillic letters)";
static const char name_bad[] = "name must be valid UTF-8 without control characters";
static const char email_bad[] = "email must look like name@example.com: printable ASCII, no spaces, exactly one @";
static const char position_bad[] =
    "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end";

static const args_field name_field = {.name = "name", .missing = "name is required", .wrong = "name must be a string",
                                      .bad = name_bad};
static const args_field email_field = {.name = "email", .wrong = "email must be a string", .bad = email_bad};
static const args_field position_field = {.name = "name", .wrong = position_bad};

static void t_person_name_is_trimmed_and_measured_after_trim(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"name\":\"  Ana Example \\n\"}", ARGS_GIVEN, "", "Ana Example", 0},
        {"{\"name\":\"\\u0410\\u043d\\u0430\"}", ARGS_GIVEN, "", "\xd0\x90\xd0\xbd\xd0\xb0", 0},
        {"{\"name\":\" \\t\\r\\n\"}", ARGS_FAILED, name_length, NULL, 0},
        {"{\"name\":\"\"}", ARGS_FAILED, name_length, NULL, 0},
        {"{\"name\":\"Ana\\tExample\"}", ARGS_FAILED, name_bad, NULL, 0},
        {"{\"name\":\"Ana\\u007f\"}", ARGS_FAILED, name_bad, NULL, 0},
        {"{\"name\":\"\\u0000Ana\"}", ARGS_FAILED, name_bad, NULL, 0},
        {"{\"name\":1}", ARGS_FAILED, "name must be a string", NULL, 0},
        {"{}", ARGS_FAILED, "name is required", NULL, 0},
    };
    static const kit_table table = {argtext_person_name, &name_field, rows, sizeof rows / sizeof rows[0]};
    core_str_t value = {NULL, 0};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
    CHECK_EQ_U64(test, argtext_person_name(argtext_kit_open(kit_filled("name", 'n', 64)), &name_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_person_name(argtext_kit_open(kit_filled("name", 'n', 65)), &name_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), name_length);
}

static void t_person_email_empty_after_trim_is_given_and_empty(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"email\":\"  \"}", ARGS_GIVEN, "", "", 0},
        {"{\"email\":\"\"}", ARGS_GIVEN, "", "", 0},
        {"{\"email\":\" Ana@Example.com\\t\"}", ARGS_GIVEN, "", "Ana@Example.com", 0},
        {"{}", ARGS_ABSENT, "", NULL, 0},
        {"{\"email\":null}", ARGS_FAILED, "email must be a string", NULL, 0},
    };
    static const kit_table table = {argtext_person_email, &email_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_person_email_needs_one_inner_at_and_printable_ascii(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"email\":\"a@b\"}", ARGS_GIVEN, "", "a@b", 0},
        {"{\"email\":\"!#~@x.y\"}", ARGS_GIVEN, "", "!#~@x.y", 0},
        {"{\"email\":\"@b\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"ab@\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"@\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"a@b@c\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"abc\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"a b@c\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"a\\u007f@c\"}", ARGS_FAILED, email_bad, NULL, 0},
        {"{\"email\":\"\\u00e4@c\"}", ARGS_FAILED, email_bad, NULL, 0},
    };
    static const kit_table table = {argtext_person_email, &email_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_person_email_length_text_comes_before_the_shape(ctest_t *test) {
    core_str_t value = {NULL, 0};
    CHECK_EQ_U64(test, argtext_person_email(argtext_kit_open(kit_filled("email", 'e', 65)), &email_field, &value),
                 ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), "email must be at most 64 bytes");
    CHECK_EQ_U64(test, argtext_person_email(argtext_kit_open(kit_filled("email", 'e', 64)), &email_field, &value),
                 ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), email_bad);
    CHECK_EQ_U64(test,
                 argtext_person_email(argtext_kit_open("{\"email\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                               "@x.yz\"}"),
                                      &email_field, &value),
                 ARGS_GIVEN);
    CHECK_EQ_U64(test, value.len, 63);
}

static void t_position_name_is_untrimmed_without_bar_or_end_space(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"name\":\"Bar staff\"}", ARGS_GIVEN, "", "Bar staff", 0},
        {"{\"name\":\"\\u0411\\u0430\\u0440\"}", ARGS_GIVEN, "", "\xd0\x91\xd0\xb0\xd1\x80", 0},
        {"{\"name\":\" Bar\"}", ARGS_FAILED, position_bad, NULL, 0},
        {"{\"name\":\"Bar \"}", ARGS_FAILED, position_bad, NULL, 0},
        {"{\"name\":\"Bar|Door\"}", ARGS_FAILED, position_bad, NULL, 0},
        {"{\"name\":\"Bar\\tDoor\"}", ARGS_FAILED, position_bad, NULL, 0},
        {"{\"name\":\"\"}", ARGS_FAILED, position_bad, NULL, 0},
        {"{\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaa\"}", ARGS_GIVEN, "", "aaaaaaaaaaaaaaaaaaaaaaaa", 0},
        {"{\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaa\"}", ARGS_FAILED, position_bad, NULL, 0},
        {"{\"name\":2}", ARGS_FAILED, position_bad, NULL, 0},
        {"{}", ARGS_ABSENT, "", NULL, 0},
    };
    static const kit_table table = {argtext_position_name, &position_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_person_and_position_names_differ_on_end_spaces(ctest_t *test) {
    static const kit_row person_rows[] = {{"{\"name\":\" Bar\"}", ARGS_GIVEN, "", "Bar", 0},
                                          {"{\"name\":\"Bar|Door\"}", ARGS_GIVEN, "", "Bar|Door", 0}};
    static const kit_table person_table = {argtext_person_name, &name_field, person_rows, 2};
    CHECK_EQ_STR(test, argtext_kit_rows(&person_table), "");
}

CTEST_SUITE("argtext_people",
            {"person_name_is_trimmed_and_measured_after_trim", t_person_name_is_trimmed_and_measured_after_trim},
            {"person_email_empty_after_trim_is_given_and_empty", t_person_email_empty_after_trim_is_given_and_empty},
            {"person_email_needs_one_inner_at_and_printable_ascii",
             t_person_email_needs_one_inner_at_and_printable_ascii},
            {"person_email_length_text_comes_before_the_shape", t_person_email_length_text_comes_before_the_shape},
            {"position_name_is_untrimmed_without_bar_or_end_space",
             t_position_name_is_untrimmed_without_bar_or_end_space},
            {"person_and_position_names_differ_on_end_spaces", t_person_and_position_names_differ_on_end_spaces})
