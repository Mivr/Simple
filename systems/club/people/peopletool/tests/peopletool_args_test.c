#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

static const char name_length[] = "name must be 1 to 64 bytes (about 32 Cyrillic letters)";
static const char email_shape[] = "email must look like name@example.com: printable ASCII, no spaces, exactly one @";
static const char person_range[] = "person must be an integer from 1 to 4294967295";

static void seed(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", "ana@example.com"), 1);
    ptfx_forget_facts();
}

static void expect_error(ctest_t *t, ptfx_tool_t tool, const char *args, const char *message) {
    bool is_error = false;
    seed(t);
    CHECK(t, ptfx_call(tool, args, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ptfx_text(), message);
    CHECK(t, strchr(ptfx_text(), '\n') == NULL);
    CHECK_EQ_U64(t, ptfx_n_facts(), 0);
}

static void expect_error_everywhere(ctest_t *t, const char *args, const char *message) {
    expect_error(t, PTFX_LIST, args, message);
    expect_error(t, PTFX_ADD, args, message);
    expect_error(t, PTFX_UPDATE, args, message);
    expect_error(t, PTFX_REMOVE, args, message);
}

static void expect_unavailable(ctest_t *t, void *ctx) {
    ptfx_tool_t tool;
    bool is_error = false;
    for (tool = PTFX_LIST; tool <= PTFX_REMOVE; tool++) {
        CHECK(t, ptfx_call_ctx(tool, ctx, "{\"bogus\":1}", &is_error));
        CHECK(t, is_error);
        CHECK_EQ_STR(t, ptfx_text(), "the list of people is not available");
    }
}

static void t_no_context_is_not_available(ctest_t *t) {
    seed(t);
    expect_unavailable(t, NULL);
}

static void t_no_people_slice_is_not_available(ctest_t *t) {
    peopletool_ctx_t empty;
    memset(&empty, 0, sizeof empty);
    seed(t);
    expect_unavailable(t, &empty);
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *t) {
    expect_error_everywhere(t, "[]", "arguments must be an object");
    expect_error_everywhere(t, "null", "arguments must be an object");
    expect_error_everywhere(t, "\"name\"", "arguments must be an object");
}

static void t_unknown_keys_name_the_known_arguments(ctest_t *t) {
    expect_error(t, PTFX_LIST, "{\"include_removed\":1,\"all\":true}",
                 "unknown argument; the argument is include_removed");
    expect_error(t, PTFX_ADD, "{\"name\":1,\"phone\":\"1\"}", "unknown argument; the arguments are name and email");
    expect_error(t, PTFX_UPDATE, "{\"person\":0,\"id\":1}",
                 "unknown argument; the arguments are person, name and email");
    expect_error(t, PTFX_REMOVE, "{\"person\":1,\"name\":\"Ana Example\"}", "unknown argument; the argument is person");
}

static void t_include_removed_must_be_a_bool(ctest_t *t) {
    expect_error(t, PTFX_LIST, "{\"include_removed\":1}", "include_removed must be true or false");
    expect_error(t, PTFX_LIST, "{\"include_removed\":\"true\"}", "include_removed must be true or false");
    expect_error(t, PTFX_LIST, "{\"include_removed\":null}", "include_removed must be true or false");
}

static void t_add_needs_a_name(ctest_t *t) {
    expect_error(t, PTFX_ADD, NULL, "name is required");
    expect_error(t, PTFX_ADD, "{}", "name is required");
    expect_error(t, PTFX_ADD, "{\"email\":\"ana@example.com\"}", "name is required");
}

static void t_name_must_be_a_string(ctest_t *t) {
    expect_error(t, PTFX_ADD, "{\"name\":7}", "name must be a string");
    expect_error(t, PTFX_ADD, "{\"name\":null}", "name must be a string");
    expect_error(t, PTFX_UPDATE, "{\"person\":1,\"name\":[\"Ana\"]}", "name must be a string");
}

static void t_name_must_be_1_to_64_bytes_after_trimming(ctest_t *t) {
    char args[128] = "{\"name\":\"";
    memset(args + 9, 'N', PEOPLE_NAME_BYTES + 1);
    memcpy(args + 9 + PEOPLE_NAME_BYTES + 1, "\"}", 3);
    expect_error(t, PTFX_ADD, "{\"name\":\"\"}", name_length);
    expect_error(t, PTFX_ADD, "{\"name\":\" \\t \"}", name_length);
    expect_error(t, PTFX_ADD, args, name_length);
    expect_error(t, PTFX_UPDATE, "{\"person\":1,\"name\":\"  \"}", name_length);
}

static void t_a_name_of_32_cyrillic_letters_fits(ctest_t *t) {
    char args[160] = "{\"name\":\"";
    size_t i;
    bool is_error = true;
    for (i = 0; i < PEOPLE_NAME_BYTES / 2; i++) memcpy(args + 9 + 2 * i, "Д", 2);
    memcpy(args + 9 + PEOPLE_NAME_BYTES, "\"}", 3);
    seed(t);
    CHECK(t, ptfx_call(PTFX_ADD, args, &is_error));
    CHECK(t, !is_error);
    CHECK(t, strncmp(ptfx_text(), "Added.\nperson 2: ДДД", 23) == 0);
}

static void t_name_must_be_text_without_control_characters(ctest_t *t) {
    static const char message[] = "name must be valid UTF-8 without control characters";
    expect_error(t, PTFX_ADD, "{\"name\":\"Ana\\u0001Example\"}", message);
    expect_error(t, PTFX_ADD, "{\"name\":\"Ana\\u0000\"}", message);
    expect_error(t, PTFX_ADD, "{\"name\":\"Ana\\u007f\"}", message);
    expect_error(t, PTFX_UPDATE, "{\"person\":1,\"name\":\"A\\tB\"}", message);
}

static void t_email_must_be_a_string(ctest_t *t) {
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira Example\",\"email\":false}", "email must be a string");
    expect_error(t, PTFX_UPDATE, "{\"person\":1,\"email\":null}", "email must be a string");
}

static void t_email_must_be_at_most_64_bytes(ctest_t *t) {
    char args[192] = "{\"name\":\"Mira\",\"email\":\"";
    size_t at = strlen(args);
    memset(args + at, 'e', PEOPLE_EMAIL_BYTES + 1);
    args[at + 10] = '@';
    memcpy(args + at + PEOPLE_EMAIL_BYTES + 1, "\"}", 3);
    expect_error(t, PTFX_ADD, args, "email must be at most 64 bytes");
}

static void t_email_must_look_like_an_address(ctest_t *t) {
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"mira.example.com\"}", email_shape);
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"mira@@example.com\"}", email_shape);
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"mi ra@example.com\"}", email_shape);
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"@example.com\"}", email_shape);
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"mira@\"}", email_shape);
    expect_error(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"мира@example.com\"}", email_shape);
    expect_error(t, PTFX_UPDATE, "{\"person\":1,\"email\":\"a\"}", email_shape);
}

static void t_name_is_checked_before_email(ctest_t *t) {
    expect_error(t, PTFX_ADD, "{\"email\":7,\"name\":7}", "name must be a string");
    expect_error(t, PTFX_UPDATE, "{\"email\":7,\"name\":\"\",\"person\":1}", name_length);
}

static void t_person_is_required(ctest_t *t) {
    expect_error(t, PTFX_UPDATE, NULL, "person is required");
    expect_error(t, PTFX_UPDATE, "{\"name\":\"Ana\"}", "person is required");
    expect_error(t, PTFX_REMOVE, NULL, "person is required");
    expect_error(t, PTFX_REMOVE, "{}", "person is required");
}

static void expect_bad_person(ctest_t *t, const char *value) {
    char args[96] = "{\"person\":";
    strcat(args, value);
    strcat(args, "}");
    expect_error(t, PTFX_REMOVE, args, person_range);
    args[strlen(args) - 1] = 0;
    strcat(args, ",\"name\":\"Ana\"}");
    expect_error(t, PTFX_UPDATE, args, person_range);
}

static void t_person_must_be_an_integer_from_1_to_the_largest_u32(ctest_t *t) {
    static const char *const values[] = {"0", "-1", "-0", "1.5", "1.0", "1e2", "\"1\"", "null", "true",
                                         "4294967296", "18446744073709551616", "[1]"};
    size_t i;
    for (i = 0; i < sizeof values / sizeof values[0]; i++) expect_bad_person(t, values[i]);
}

static void t_person_is_checked_before_name_and_email(ctest_t *t) {
    expect_error(t, PTFX_UPDATE, "{\"name\":7,\"email\":7}", "person is required");
    expect_error(t, PTFX_UPDATE, "{\"name\":7,\"person\":0}", person_range);
}

static void t_update_needs_a_name_or_an_email(ctest_t *t) {
    expect_error(t, PTFX_UPDATE, "{\"person\":1}", "give name, email or both");
    expect_error(t, PTFX_UPDATE, "{\"person\":9}", "give name, email or both");
}

static void expect_not_recorded(ctest_t *t, ptfx_tool_t tool, const char *args) {
    bool is_error = false;
    CHECK(t, ptfx_open_without_log_room());
    CHECK(t, ptfx_call(tool, args, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ptfx_text(), "the change could not be recorded");
}

static void t_a_command_that_cannot_be_logged_is_a_tool_error(ctest_t *t) {
    expect_not_recorded(t, PTFX_ADD, "{\"name\":\"Mira Example\"}");
    expect_not_recorded(t, PTFX_UPDATE, "{\"person\":1,\"name\":\"Mira Example\"}");
    expect_not_recorded(t, PTFX_REMOVE, "{\"person\":1}");
    expect_not_recorded(t, PTFX_ADD,
                        "{\"name\":\"Aleksandra Konstantinova Example Long\","
                        "\"email\":\"aleksandra.konstantinova@example.com\"}");
}

static void t_missing_text_or_error_flag_fails_the_call(ctest_t *t) {
    ptfx_tool_t tool;
    bool is_error = false;
    core_buf_t text;
    char storage[64];
    seed(t);
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    for (tool = PTFX_LIST; tool <= PTFX_REMOVE; tool++) {
        CHECK(t, !ptfx_tool(tool)->call(ptfx_ctx(), NULL, NULL, &is_error));
        CHECK(t, !ptfx_tool(tool)->call(ptfx_ctx(), NULL, &text, NULL));
    }
}

static void t_a_text_buffer_that_overflows_fails_the_call(ctest_t *t) {
    bool is_error = false;
    core_buf_t text;
    char storage[8];
    seed(t);
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    CHECK(t, !ptfx_tool(PTFX_LIST)->call(ptfx_ctx(), NULL, &text, &is_error));
}

CTEST_SUITE("peopletool_args",
    {"no_context_is_not_available", t_no_context_is_not_available},
    {"no_people_slice_is_not_available", t_no_people_slice_is_not_available},
    {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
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
    {"update_needs_a_name_or_an_email", t_update_needs_a_name_or_an_email},
    {"a_command_that_cannot_be_logged_is_a_tool_error", t_a_command_that_cannot_be_logged_is_a_tool_error},
    {"missing_text_or_error_flag_fails_the_call", t_missing_text_or_error_flag_fails_the_call},
    {"a_text_buffer_that_overflows_fails_the_call", t_a_text_buffer_that_overflows_fails_the_call})
