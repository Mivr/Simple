#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

static const char name_length[] = "name must be 1 to 64 bytes (about 32 Cyrillic letters)";
static const char email_shape[] = "email must look like name@example.com: printable ASCII, no spaces, exactly one @";
static const char person_range[] = "person must be an integer from 1 to 4294967295";

static void expect_error(ctest_t *test, uint16_t tool, const char *arguments, const char *text) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, people_ask_bench_refused(tool, arguments, text));
    CHECK(test, strchr(text, '\n') == NULL);
}

static void t_unknown_keys_name_the_known_arguments(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_LIST, "{\"include_removed\":1,\"all\":true}",
                 "unknown argument; the argument is include_removed");
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":1,\"phone\":\"1\"}",
                 "unknown argument; the arguments are name and email");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":0,\"id\":1}",
                 "unknown argument; the arguments are person, name and email");
    expect_error(test, PEOPLE_TOOL_REMOVE, "{\"person\":1,\"name\":\"Ana Example\"}",
                 "unknown argument; the argument is person");
}

static void t_include_removed_must_be_a_bool(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_LIST, "{\"include_removed\":1}", "include_removed must be true or false");
    expect_error(test, PEOPLE_TOOL_LIST, "{\"include_removed\":\"true\"}", "include_removed must be true or false");
    expect_error(test, PEOPLE_TOOL_LIST, "{\"include_removed\":null}", "include_removed must be true or false");
}

static void t_add_needs_a_name(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_ADD, "{}", "name is required");
    expect_error(test, PEOPLE_TOOL_ADD, "{\"email\":\"ana@example.com\"}", "name is required");
}

static void t_name_must_be_a_string(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":7}", "name must be a string");
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":null}", "name must be a string");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":1,\"name\":[\"Ana\"]}", "name must be a string");
}

static void t_name_must_be_1_to_64_bytes_after_trimming(ctest_t *test) {
    char arguments[128] = "{\"name\":\"";
    memset(arguments + 9, 'N', PEOPLE_NAME_MAX + 1);
    memcpy(arguments + 9 + PEOPLE_NAME_MAX + 1, "\"}", 3);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"\"}", name_length);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\" \\t \"}", name_length);
    expect_error(test, PEOPLE_TOOL_ADD, arguments, name_length);
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":1,\"name\":\"  \"}", name_length);
}

static void t_a_name_of_32_cyrillic_letters_fits(ctest_t *test) {
    char arguments[160] = "{\"name\":\"";
    char name[PEOPLE_NAME_MAX + 1] = {0};
    for (size_t index = 0; index < PEOPLE_NAME_MAX / 2; index++) memcpy(name + 2 * index, "Д", 2);
    snprintf(arguments, sizeof arguments, "{\"name\":\"%s\"}", name);
    CHECK(test, people_ask_bench_open());
    CHECK_EQ_U64(test, strlen(name), PEOPLE_NAME_MAX);
    CHECK(test, ask_bench_added(arguments, name, ""));
}

static void t_name_must_be_text_without_control_characters(ctest_t *test) {
    static const char text[] = "name must be valid UTF-8 without control characters";
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Ana\\u0001Example\"}", text);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Ana\\u0000\"}", text);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Ana\\u007f\"}", text);
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":1,\"name\":\"A\\tB\"}", text);
}

static void t_email_must_be_a_string(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira Example\",\"email\":false}", "email must be a string");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":1,\"email\":null}", "email must be a string");
}

static void t_email_must_be_at_most_64_bytes(ctest_t *test) {
    char arguments[192] = "{\"name\":\"Mira\",\"email\":\"";
    size_t start = strlen(arguments);
    memset(arguments + start, 'e', PEOPLE_EMAIL_MAX + 1);
    arguments[start + 10] = '@';
    memcpy(arguments + start + PEOPLE_EMAIL_MAX + 1, "\"}", 3);
    expect_error(test, PEOPLE_TOOL_ADD, arguments, "email must be at most 64 bytes");
}

static void t_email_must_look_like_an_address(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira\",\"email\":\"mira.example.com\"}", email_shape);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira\",\"email\":\"mira@@example.com\"}", email_shape);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira\",\"email\":\"mi ra@example.com\"}", email_shape);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira\",\"email\":\"@example.com\"}", email_shape);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira\",\"email\":\"mira@\"}", email_shape);
    expect_error(test, PEOPLE_TOOL_ADD, "{\"name\":\"Mira\",\"email\":\"мира@example.com\"}", email_shape);
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":1,\"email\":\"a\"}", email_shape);
}

static void t_name_is_checked_before_email(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_ADD, "{\"email\":7,\"name\":7}", "name must be a string");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"email\":7,\"name\":\"\",\"person\":1}", name_length);
}

static void t_person_is_required(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_UPDATE, "{}", "person is required");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"name\":\"Ana\"}", "person is required");
    expect_error(test, PEOPLE_TOOL_REMOVE, "{}", "person is required");
}

static void expect_bad_person(ctest_t *test, const char *value) {
    char arguments[96];
    snprintf(arguments, sizeof arguments, "{\"person\":%s}", value);
    expect_error(test, PEOPLE_TOOL_REMOVE, arguments, person_range);
    snprintf(arguments, sizeof arguments, "{\"person\":%s,\"name\":\"Ana\"}", value);
    expect_error(test, PEOPLE_TOOL_UPDATE, arguments, person_range);
}

static void t_person_must_be_an_integer_from_1_to_the_largest_u32(ctest_t *test) {
    static const char *const values[] = {"0", "-1", "-0", "1.5", "1.0", "1e2", "\"1\"", "null", "true",
                                         "4294967296", "18446744073709551616", "[1]"};
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) expect_bad_person(test, values[index]);
}

static void t_person_is_checked_before_name_and_email(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"name\":7,\"email\":7}", "person is required");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"name\":7,\"person\":0}", person_range);
}

static void t_update_needs_a_name_or_an_email(ctest_t *test) {
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":1}", "give name, email or both");
    expect_error(test, PEOPLE_TOOL_UPDATE, "{\"person\":9}", "give name, email or both");
}

CTEST_SUITE("people_ask_args",
    {"unknown_keys_name_the_known_arguments", t_unknown_keys_name_the_known_arguments},
    {"include_removed_must_be_a_bool", t_include_removed_must_be_a_bool},
    {"add_needs_a_name", t_add_needs_a_name},
    {"name_must_be_a_string", t_name_must_be_a_string},
    {"name_must_be_1_to_64_bytes_after_trimming", t_name_must_be_1_to_64_bytes_after_trimming},
    {"a_name_of_32_cyrillic_letters_fits", t_a_name_of_32_cyrillic_letters_fits},
    {"name_must_be_text_without_control_characters", t_name_must_be_text_without_control_characters},
    {"email_must_be_a_string", t_email_must_be_a_string},
    {"email_must_be_at_most_64_bytes", t_email_must_be_at_most_64_bytes},
    {"email_must_look_like_an_address", t_email_must_look_like_an_address},
    {"name_is_checked_before_email", t_name_is_checked_before_email},
    {"person_is_required", t_person_is_required},
    {"person_must_be_an_integer_from_1_to_the_largest_u32", t_person_must_be_an_integer_from_1_to_the_largest_u32},
    {"person_is_checked_before_name_and_email", t_person_is_checked_before_name_and_email},
    {"update_needs_a_name_or_an_email", t_update_needs_a_name_or_an_email})
