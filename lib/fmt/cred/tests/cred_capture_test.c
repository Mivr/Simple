#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { BODY_ROOM = 12000 };

static credfx_template g_rules;
static char g_body[BODY_ROOM];

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static core_str_t one_rule(const char *name) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, name);
    return credfx_str(&g_rules);
}

static bool all_empty(const cred_captured *captured) {
    static const cred_captured empty;
    return memcmp(captured, &empty, sizeof empty) == 0;
}

static cred_rc capture_one(const char *name, const char *body, cred_captured *captured) {
    return cred_capture(one_rule(name), view(body), captured);
}

static void t_a_top_level_string_field_is_captured(ctest_t *test) {
    cred_captured captured;
    static const char body[] = "{\"expires_in\":3600,\"ses\":\"Ab12-x.y_Z~\",\"list\":[1,{\"ses\":2}]}";
    CHECK(test, capture_one("ses", body, &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.count, 1);
    CHECK(test, core_str_eq(captured.names[0], view("ses")));
    CHECK(test, core_str_eq(captured.values[0], view("Ab12-x.y_Z~")));
    CHECK(test, captured.values[0].ptr > body && captured.values[0].ptr < body + sizeof body);
}

static void t_a_field_found_twice_is_twice(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("ses", "{\"ses\":\"first1\",\"ses\":\"second2\"}", &captured) == CRED_TWICE);
    CHECK(test, all_empty(&captured));
    CHECK(test, capture_one("ses", "{\"ses\":\"first1\",\"other\":1,\"ses\":5}", &captured) == CRED_TWICE);
    CHECK(test, all_empty(&captured));
}

static void t_a_field_only_nested_is_not_found(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("ses", "{\"data\":{\"ses\":\"hidden99\"}}", &captured) == CRED_NOT_FOUND);
    CHECK(test, all_empty(&captured));
    CHECK(test, capture_one("ses", "{\"rows\":[{\"ses\":\"hidden99\"}]}", &captured) == CRED_NOT_FOUND);
    CHECK(test, capture_one("ses", "[{\"ses\":\"hidden99\"}]", &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_an_escaped_value_is_malformed(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("ses", "{\"ses\":\"\\u0041bc\"}", &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
    CHECK(test, capture_one("ses", "{\"ses\":\"ab\\/c\"}", &captured) == CRED_MALFORMED);
    CHECK(test, capture_one("ses", "{\"ses\":\"abc\\\"\"}", &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_an_escaped_key_naming_the_rule_is_malformed(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("ses", "{\"s\\u0065s\":\"plain12\"}", &captured) == CRED_MALFORMED);
    CHECK(test, capture_one("ses", "{\"ses\":\"plain12\",\"\\u0073es\":\"other34\"}", &captured) == CRED_MALFORMED);
    CHECK(test, capture_one("ses", "{\"\\u0073ex\":\"other34\",\"ses\":\"plain12\"}", &captured) == CRED_OK);
    CHECK(test, core_str_eq(captured.values[0], view("plain12")));
    CHECK(test, capture_one("ses", "{\"s\\nes\":\"other34\",\"ses\":\"plain12\"}", &captured) == CRED_OK);
}

static void t_a_field_of_another_type_is_malformed(ctest_t *test) {
    static const char *const bodies[] = {"{\"ses\":12}",     "{\"ses\":true}",       "{\"ses\":null}",
                                         "{\"ses\":false}",  "{\"ses\":{\"a\":\"b\"}}", "{\"ses\":[\"abc\"]}",
                                         "{\"ses\":-1.5e3}", "{\"ses\":\"\"}"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        cred_captured captured;
        CHECK(test, capture_one("ses", bodies[index], &captured) == CRED_MALFORMED);
        CHECK(test, all_empty(&captured));
    }
}

static void t_a_value_with_a_byte_outside_0x21_to_0x7e_is_malformed(ctest_t *test) {
    static const char *const bodies[] = {"{\"ses\":\"ab cd\"}", "{\"ses\":\"ab\xc3\xa9\"}", "{\"ses\":\"ab\x7f\"}"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        cred_captured captured;
        CHECK(test, capture_one("ses", bodies[index], &captured) == CRED_MALFORMED);
        CHECK(test, all_empty(&captured));
    }
}

static size_t body_with_value_of(size_t length) {
    size_t used = 0;
    memcpy(g_body, "{\"access_token\":\"", 17);
    used = 17;
    memset(g_body + used, 'T', length);
    used += length;
    memcpy(g_body + used, "\"}", 2);
    return used + 2;
}

static void t_a_value_of_4096_bytes_is_captured_and_4097_is_too_long(ctest_t *test) {
    cred_captured captured;
    core_str_t body = {g_body, body_with_value_of(CRED_VALUE_MAX)};
    CHECK(test, cred_capture(one_rule("access_token"), body, &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.values[0].len, CRED_VALUE_MAX);
    body.len = body_with_value_of(CRED_VALUE_MAX + 1);
    CHECK(test, cred_capture(one_rule("access_token"), body, &captured) == CRED_TOO_LONG);
    CHECK(test, all_empty(&captured));
    body.len = body_with_value_of(1);
    CHECK(test, cred_capture(one_rule("access_token"), body, &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.values[0].len, 1);
}

static void t_an_absent_field_is_not_found(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("ses", "{}", &captured) == CRED_NOT_FOUND);
    CHECK(test, capture_one("ses", "{\"sess\":\"abc\",\"se\":\"abc\",\"Ses\":\"abc\"}", &captured) == CRED_NOT_FOUND);
    CHECK(test, all_empty(&captured));
}

static void t_an_error_body_echoing_a_secret_under_another_name_captures_none(ctest_t *test) {
    cred_captured captured;
    static const char body[] = "{\"error\":\"invalid\",\"echo\":\"S3cretSessionValue\",\"detail\":{\"ses\":\"S3cret\"}}";
    CHECK(test, capture_one("ses", body, &captured) == CRED_NOT_FOUND);
    CHECK(test, all_empty(&captured));
}

static void t_a_body_that_is_not_one_json_object_is_malformed(ctest_t *test) {
    static const char *const bodies[] = {"",       "ses",
                                         "\"ses\"", "{\"ses\":\"abc\"",
                                         "{\"ses\":\"abc\"} x", "{\"ses\":\"abc\",}",
                                         "{\"ses\":\"abc\"}{\"ses\":\"abc\"}", "<html>ses=abc</html>"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        cred_captured captured;
        CHECK(test, capture_one("ses", bodies[index], &captured) == CRED_MALFORMED);
        CHECK(test, all_empty(&captured));
    }
}

static void t_a_broken_tail_after_the_field_fails_the_capture(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("ses", "{\"ses\":\"abc\",\"x\":tru}", &captured) == CRED_MALFORMED);
    CHECK(test, capture_one("ses", "{\"ses\":\"abc\",\"x\":\"\xff\"}", &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_every_rule_must_be_met(ctest_t *test) {
    cred_captured captured;
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "ses");
    credfx_text(&g_rules, CRED_TAKEN, "access_token");
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"access_token\":\"tok1\",\"ses\":\"ses2\"}"), &captured) ==
                    CRED_OK);
    CHECK_EQ_U64(test, captured.count, 2);
    CHECK(test, core_str_eq(captured.values[0], view("ses2")));
    CHECK(test, core_str_eq(captured.values[1], view("tok1")));
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"access_token\":\"tok1\"}"), &captured) == CRED_NOT_FOUND);
    CHECK(test, all_empty(&captured));
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"access_token\":\"tok1\",\"ses\":7}"), &captured) ==
                    CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_four_rules_are_allowed_and_five_are_malformed(ctest_t *test) {
    static const char *const names[] = {"one", "two", "three", "four", "five"};
    cred_captured captured;
    credfx_clear(&g_rules);
    for (size_t index = 0; index < 4; index++) {
        credfx_text(&g_rules, CRED_TAKEN, names[index]);
    }
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"four\":\"d\",\"three\":\"c\",\"two\":\"b\",\"one\":\"a\"}"),
                             &captured) == CRED_OK);
    CHECK(test, core_str_eq(captured.values[3], view("d")));
    credfx_text(&g_rules, CRED_TAKEN, names[4]);
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"one\":\"a\"}"), &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_malformed_rules_are_refused_before_the_body_is_read(ctest_t *test) {
    cred_captured captured;
    core_str_t body = view("{\"ses\":\"abc\"}");
    credfx_clear(&g_rules);
    CHECK(test, cred_capture(credfx_str(&g_rules), body, &captured) == CRED_MALFORMED);
    credfx_text(&g_rules, CRED_SECRET, "ses");
    CHECK(test, cred_capture(credfx_str(&g_rules), body, &captured) == CRED_MALFORMED);
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "ses");
    credfx_text(&g_rules, CRED_TAKEN, "ses");
    CHECK(test, cred_capture(credfx_str(&g_rules), body, &captured) == CRED_MALFORMED);
    CHECK(test, cred_capture(one_rule("se s"), body, &captured) == CRED_MALFORMED);
    CHECK(test, cred_capture(one_rule(""), body, &captured) == CRED_MALFORMED);
    g_rules.len--;
    CHECK(test, cred_capture(credfx_str(&g_rules), body, &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_a_path_names_a_key_of_a_top_level_object(ctest_t *test) {
    cred_captured captured;
    static const char body[] = "{\"status\":\"1\",\"data\":{\"user\":\"u1\",\"session_id\":\"Ab12Cd34\"},\"session_id\":7}";
    CHECK(test, capture_one("data.session_id", body, &captured) == CRED_OK);
    CHECK(test, core_str_eq(captured.names[0], view("data.session_id")));
    CHECK(test, core_str_eq(captured.values[0], view("Ab12Cd34")));
    CHECK(test, capture_one("data.session_id", "{\"data\":{\"inner\":{\"session_id\":\"x1\"}}}", &captured) ==
                    CRED_NOT_FOUND);
    CHECK(test, capture_one("data.session_id", "{\"session_id\":\"x1\",\"data.session_id\":\"x2\"}", &captured) ==
                    CRED_NOT_FOUND);
    CHECK(test, capture_one("data.session_id", "{\"data\":[{\"session_id\":\"x1\"}]}", &captured) == CRED_NOT_FOUND);
    CHECK(test, capture_one("data.session_id", "{\"data\":null,\"other\":{\"session_id\":\"x1\"}}", &captured) ==
                    CRED_NOT_FOUND);
    CHECK(test, all_empty(&captured));
}

static void t_a_repeated_parent_or_child_is_twice(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("data.ses", "{\"data\":{\"ses\":\"a1\"},\"data\":{\"x\":1}}", &captured) == CRED_TWICE);
    CHECK(test, all_empty(&captured));
    CHECK(test, capture_one("data.ses", "{\"data\":{\"x\":1},\"data\":{\"ses\":\"a1\"}}", &captured) == CRED_TWICE);
    CHECK(test, capture_one("data.ses", "{\"data\":{\"ses\":\"a1\",\"ses\":\"b2\"}}", &captured) == CRED_TWICE);
    CHECK(test, all_empty(&captured));
}

static void t_an_escaped_parent_or_child_key_is_malformed(ctest_t *test) {
    cred_captured captured;
    CHECK(test, capture_one("data.ses", "{\"d\\u0061ta\":{\"ses\":\"a1\"}}", &captured) == CRED_MALFORMED);
    CHECK(test, capture_one("data.ses", "{\"data\":{\"s\\u0065s\":\"a1\"}}", &captured) == CRED_MALFORMED);
    CHECK(test, capture_one("data.ses", "{\"data\":{\"ses\":\"\\u0061\"}}", &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

static void t_paths_share_a_parent_and_sit_beside_top_level_keys(ctest_t *test) {
    cred_captured captured;
    static const char body[] = "{\"data\":{\"b\":\"bee2\",\"a\":\"ay1\"},\"a\":\"top3\"}";
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "data.a");
    credfx_text(&g_rules, CRED_TAKEN, "data.b");
    credfx_text(&g_rules, CRED_TAKEN, "a");
    CHECK(test, cred_capture(credfx_str(&g_rules), view(body), &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.count, 3);
    CHECK(test, core_str_eq(captured.values[0], view("ay1")));
    CHECK(test, core_str_eq(captured.values[1], view("bee2")));
    CHECK(test, core_str_eq(captured.values[2], view("top3")));
}

static void t_a_path_of_more_than_two_keys_is_malformed(ctest_t *test) {
    cred_captured captured;
    core_str_t body = view("{\"a\":{\"b\":{\"c\":\"x1\"}}}");
    static const char *const names[] = {"a.b.c", ".a", "a.", "a..b", "."};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, cred_capture(one_rule(names[index]), body, &captured) == CRED_MALFORMED);
    }
    CHECK(test, all_empty(&captured));
}

static void t_null_arguments_are_malformed(ctest_t *test) {
    cred_captured captured;
    core_str_t none = {NULL, 0};
    CHECK(test, cred_capture(one_rule("ses"), view("{\"ses\":\"abc\"}"), NULL) == CRED_MALFORMED);
    CHECK(test, cred_capture(none, view("{\"ses\":\"abc\"}"), &captured) == CRED_MALFORMED);
    CHECK(test, cred_capture(one_rule("ses"), none, &captured) == CRED_MALFORMED);
    CHECK(test, all_empty(&captured));
}

CTEST_SUITE("cred_capture", {"a_top_level_string_field_is_captured", t_a_top_level_string_field_is_captured},
            {"a_field_found_twice_is_twice", t_a_field_found_twice_is_twice},
            {"a_field_only_nested_is_not_found", t_a_field_only_nested_is_not_found},
            {"an_escaped_value_is_malformed", t_an_escaped_value_is_malformed},
            {"an_escaped_key_naming_the_rule_is_malformed", t_an_escaped_key_naming_the_rule_is_malformed},
            {"a_field_of_another_type_is_malformed", t_a_field_of_another_type_is_malformed},
            {"a_value_with_a_byte_outside_0x21_to_0x7e_is_malformed",
             t_a_value_with_a_byte_outside_0x21_to_0x7e_is_malformed},
            {"a_value_of_4096_bytes_is_captured_and_4097_is_too_long",
             t_a_value_of_4096_bytes_is_captured_and_4097_is_too_long},
            {"an_absent_field_is_not_found", t_an_absent_field_is_not_found},
            {"an_error_body_echoing_a_secret_under_another_name_captures_none",
             t_an_error_body_echoing_a_secret_under_another_name_captures_none},
            {"a_body_that_is_not_one_json_object_is_malformed", t_a_body_that_is_not_one_json_object_is_malformed},
            {"a_broken_tail_after_the_field_fails_the_capture", t_a_broken_tail_after_the_field_fails_the_capture},
            {"every_rule_must_be_met", t_every_rule_must_be_met},
            {"four_rules_are_allowed_and_five_are_malformed", t_four_rules_are_allowed_and_five_are_malformed},
            {"malformed_rules_are_refused_before_the_body_is_read",
             t_malformed_rules_are_refused_before_the_body_is_read},
            {"a_path_names_a_key_of_a_top_level_object", t_a_path_names_a_key_of_a_top_level_object},
            {"a_repeated_parent_or_child_is_twice", t_a_repeated_parent_or_child_is_twice},
            {"an_escaped_parent_or_child_key_is_malformed", t_an_escaped_parent_or_child_key_is_malformed},
            {"paths_share_a_parent_and_sit_beside_top_level_keys",
             t_paths_share_a_parent_and_sit_beside_top_level_keys},
            {"a_path_of_more_than_two_keys_is_malformed", t_a_path_of_more_than_two_keys_is_malformed},
            {"null_arguments_are_malformed", t_null_arguments_are_malformed})
