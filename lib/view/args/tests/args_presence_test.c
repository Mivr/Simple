#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const update_names[] = {"person", "name", "email"};
static const args_keys update_keys = {.names = update_names, .count = 3, .echo = ARGS_ECHO_NONE,
                                      .before = "unknown argument; the arguments are person, name and email",
                                      .after = ""};
static const args_field person_field = {.name = "person", .missing = "person is required",
                                        .wrong = "person must be an integer from 1 to 4294967295",
                                        .low = 1, .high = 4294967295};
static const args_field name_field = {.name = "name", .wrong = "name must be a string"};
static const args_field email_field = {.name = "email", .wrong = "email must be a string"};
static const args_field product_field = {.name = "product_id", .missing = "product_id is required"};
static const args_field pay_field = {.name = "pay_cents"};

static const char *update_answer(const char *json) {
    args_reader *reader = args_kit_open(json);
    uint64_t person = 0;
    core_str_t name = {NULL, 0};
    core_str_t email = {NULL, 0};
    args_rc name_rc;
    args_rc email_rc;
    (void)args_known(reader, &update_keys);
    (void)args_u64(reader, &person_field, &person);
    name_rc = args_string(reader, &name_field, &name);
    email_rc = args_string(reader, &email_field, &email);
    if (name_rc == ARGS_ABSENT && email_rc == ARGS_ABSENT) args_fail(reader, "give name, email or both");
    return args_failing(reader) ? args_kit_text() : "passed";
}

static void t_an_ask_is_a_straight_sequence_and_the_first_failure_answers(ctest_t *test) {
    CHECK_EQ_STR(test, update_answer("{\"person\":0,\"id\":1}"),
                 "unknown argument; the arguments are person, name and email");
    CHECK_EQ_STR(test, update_answer("{\"name\":7}"), "person is required");
    CHECK_EQ_STR(test, update_answer("{\"person\":\"x\",\"name\":7}"), "person must be an integer from 1 to 4294967295");
    CHECK_EQ_STR(test, update_answer("{\"person\":2,\"name\":7,\"email\":8}"), "name must be a string");
    CHECK_EQ_STR(test, update_answer("{\"person\":2,\"email\":8}"), "email must be a string");
    CHECK_EQ_STR(test, update_answer("{\"person\":2}"), "give name, email or both");
    CHECK_EQ_STR(test, update_answer("{\"person\":2,\"email\":\"\"}"), "passed");
}

static void t_a_reader_never_writes_when_it_passes(ctest_t *test) {
    CHECK_EQ_STR(test, update_answer("{\"person\":2,\"name\":\"Ana Example\",\"email\":\"ana@example.com\"}"),
                 "passed");
    CHECK_EQ_STR(test, args_kit_text(), "");
}

static void t_presence_gives_either_json_type_to_the_format_reader(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"product_id\":\"new-231\"}");
    const json_value_t *value = NULL;
    CHECK_EQ_U64(test, args_presence(reader, &product_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, json_type(value), JSON_STRING);
    reader = args_kit_open("{\"product_id\":17}");
    CHECK_EQ_U64(test, args_presence(reader, &product_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, json_type(value), JSON_NUMBER);
    reader = args_kit_open("{}");
    CHECK_EQ_U64(test, args_presence(reader, &product_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "product_id is required");
    CHECK_EQ_U64(test, json_type(value), JSON_NUMBER);
}

static void t_presence_of_a_null_member_is_given(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"pay_cents\":null}");
    const json_value_t *value = NULL;
    CHECK_EQ_U64(test, args_presence(reader, &pay_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, json_type(value), JSON_NULL);
    CHECK(test, !args_failing(reader));
}

static void t_presence_optional_and_absent_leaves_the_value(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"other\":1}");
    const json_value_t *value = args_value(reader, "other");
    CHECK_EQ_U64(test, args_presence(reader, &pay_field, &value), ARGS_ABSENT);
    CHECK(test, value == args_value(reader, "other"));
    CHECK(test, !args_failing(reader));
}

static void t_presence_refuses_missing_parts_and_fails_the_reader(ctest_t *test) {
    static const args_field nameless = {.name = NULL};
    args_reader *reader = args_kit_open("{}");
    const json_value_t *value = NULL;
    CHECK_EQ_U64(test, args_presence(reader, NULL, &value), ARGS_FAILED);
    CHECK(test, args_failing(reader));
    reader = args_kit_open("{}");
    CHECK_EQ_U64(test, args_presence(reader, &nameless, &value), ARGS_FAILED);
    reader = args_kit_open("{}");
    CHECK_EQ_U64(test, args_presence(reader, &pay_field, NULL), ARGS_FAILED);
    reader = args_kit_open("{}");
    CHECK_EQ_U64(test, args_bool(reader, &pay_field, NULL), ARGS_FAILED);
    CHECK_EQ_U64(test, args_presence(NULL, &pay_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "");
}

static void t_fail_keeps_the_first_text(ctest_t *test) {
    args_reader *reader = args_kit_open("{}");
    args_fail(reader, "give title, body or both");
    args_fail(reader, "second");
    args_fail_named(reader, "title", " is required");
    CHECK_EQ_STR(test, args_kit_text(), "give title, body or both");
    args_fail(NULL, "x");
}

static void t_fail_named_writes_the_name_then_the_rest(ctest_t *test) {
    args_reader *reader = args_kit_open("{}");
    args_fail_named(reader, "title", " must not be empty");
    CHECK(test, args_failing(reader));
    CHECK_EQ_STR(test, args_kit_text(), "title must not be empty");
    reader = args_kit_open("{}");
    args_fail_named(reader, NULL, NULL);
    CHECK(test, args_failing(reader));
    CHECK_EQ_STR(test, args_kit_text(), "");
    args_fail_named(NULL, "a", "b");
}

static void t_known_after_a_failure_does_nothing(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"x\":1}");
    args_fail(reader, "first");
    CHECK(test, !args_known(reader, &update_keys));
    CHECK(test, !args_known(NULL, &update_keys));
    CHECK_EQ_STR(test, args_kit_text(), "first");
}

static void t_the_first_unknown_key_in_source_order_answers(ctest_t *test) {
    static const args_keys keys = {.names = update_names, .count = 3, .echo = ARGS_ECHO_RAW,
                                   .before = "unknown argument: ", .after = "."};
    CHECK_EQ_STR(test, kit_unknown("{\"person\":1,\"zz\":1,\"aa\":2}", &keys), "unknown argument: zz.");
    CHECK_EQ_STR(test, kit_unknown("{\"Person\":1}", &keys), "unknown argument: Person.");
    CHECK_EQ_STR(test, kit_unknown("{\"person \":1}", &keys), "unknown argument: person .");
}

static void t_a_key_table_with_null_names_knows_nothing(ctest_t *test) {
    static const char *const holes[] = {NULL, "person"};
    static const args_keys keys = {.names = holes, .count = 2, .echo = ARGS_ECHO_RAW, .before = "u:", .after = NULL};
    static const args_keys nameless = {.names = NULL, .count = 2, .echo = ARGS_ECHO_RAW, .before = NULL, .after = "!"};
    args_reader *reader = args_kit_open("{\"person\":1}");
    CHECK(test, args_known(reader, &keys));
    CHECK_EQ_STR(test, kit_unknown("{\"x\":1}", &keys), "u:x");
    CHECK_EQ_STR(test, kit_unknown("{\"person\":1}", &nameless), "person!");
}

CTEST_SUITE("args_presence",
            {"an_ask_is_a_straight_sequence_and_the_first_failure_answers",
             t_an_ask_is_a_straight_sequence_and_the_first_failure_answers},
            {"a_reader_never_writes_when_it_passes", t_a_reader_never_writes_when_it_passes},
            {"presence_gives_either_json_type_to_the_format_reader",
             t_presence_gives_either_json_type_to_the_format_reader},
            {"presence_of_a_null_member_is_given", t_presence_of_a_null_member_is_given},
            {"presence_optional_and_absent_leaves_the_value", t_presence_optional_and_absent_leaves_the_value},
            {"presence_refuses_missing_parts_and_fails_the_reader",
             t_presence_refuses_missing_parts_and_fails_the_reader},
            {"fail_keeps_the_first_text", t_fail_keeps_the_first_text},
            {"fail_named_writes_the_name_then_the_rest", t_fail_named_writes_the_name_then_the_rest},
            {"known_after_a_failure_does_nothing", t_known_after_a_failure_does_nothing},
            {"the_first_unknown_key_in_source_order_answers", t_the_first_unknown_key_in_source_order_answers},
            {"a_key_table_with_null_names_knows_nothing", t_a_key_table_with_null_names_knows_nothing})
