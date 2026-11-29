#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"

core_str_t tk_s(const char *text);
core_str_t tk_token(core_str_t header, core_str_t payload);
core_str_t tk_example(void);
core_str_t tk_with_payload(const char *payload);

enum { CANARY = 0x5A };

static uint8_t g_scratch[CLAIMS_SCRATCH_BYTES + 1];
static bool g_found;

static claims_rc_t look_in(core_str_t token, claims_segment_t segment, const char *name, core_str_t value) {
    g_found = true;
    return claims_has_string(token, segment, tk_s(name), value, g_scratch, CLAIMS_SCRATCH_BYTES, &g_found);
}

static claims_rc_t look(const char *payload, const char *value) {
    return look_in(tk_with_payload(payload), CLAIMS_PAYLOAD, "aud", tk_s(value));
}

static void expect_found(ctest_t *t, claims_rc_t rc, bool want) {
    CHECK_EQ_I64(t, rc, CLAIMS_OK);
    CHECK_EQ_U64(t, g_found, want);
}

static void expect_failure(ctest_t *t, claims_rc_t rc, claims_rc_t want) {
    CHECK_EQ_I64(t, rc, want);
    CHECK_EQ_U64(t, g_found, false);
}

static void t_string_value_is_found_only_when_equal(ctest_t *t) {
    expect_found(t, look("{\"aud\":\"tag-1\"}", "tag-1"), true);
    expect_found(t, look("{\"aud\":\"tag-1\"}", "tag-2"), false);
    expect_found(t, look("{\"aud\":\"tag-1\"}", "tag-"), false);
    expect_found(t, look("{\"aud\":\"tag-1\"}", "tag-1x"), false);
    expect_found(t, look("{\"aud\":\"Tag-1\"}", "tag-1"), false);
}

static void t_array_value_is_found_at_first_and_last_element(ctest_t *t) {
    expect_found(t, look("{\"aud\":[\"tag-1\",\"tag-2\",\"tag-3\"]}", "tag-1"), true);
    expect_found(t, look("{\"aud\":[\"tag-1\",\"tag-2\",\"tag-3\"]}", "tag-3"), true);
    expect_found(t, look("{\"aud\":[\"tag-1\"]}", "tag-1"), true);
}

static void t_array_without_the_value_is_not_found(ctest_t *t) {
    expect_found(t, look("{\"aud\":[\"tag-1\",\"tag-2\"]}", "tag-9"), false);
    expect_found(t, look("{\"aud\":[]}", "tag-1"), false);
}

static void t_value_is_compared_after_unescaping(ctest_t *t) {
    expect_found(t, look("{\"aud\":\"t\\u0061g\"}", "tag"), true);
    expect_found(t, look("{\"\\u0061ud\":[\"x\",\"t\\u0061g\"]}", "tag"), true);
    expect_found(t, look_in(tk_with_payload("{\"aud\":\"a\\u0000b\"}"), CLAIMS_PAYLOAD, "aud",
                            (core_str_t){"a\0b", 3}),
                 true);
}

static void t_empty_value_matches_only_an_empty_string(ctest_t *t) {
    expect_found(t, look("{\"aud\":\"\"}", ""), true);
    expect_found(t, look_in(tk_with_payload("{\"aud\":[\"x\",\"\"]}"), CLAIMS_PAYLOAD, "aud", (core_str_t){NULL, 0}),
                 true);
    expect_found(t, look("{\"aud\":\"x\"}", ""), false);
}

static void t_value_that_is_neither_string_nor_list_of_strings_is_not_string(ctest_t *t) {
    expect_failure(t, look("{\"aud\":42}", "42"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":null}", "tag"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":true}", "tag"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":{\"tag\":\"tag\"}}", "tag"), CLAIMS_E_NOT_STRING);
}

static void t_array_holding_anything_but_strings_is_not_string(ctest_t *t) {
    expect_failure(t, look("{\"aud\":[\"tag\",1]}", "tag"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":[1,\"tag\"]}", "tag"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":[\"tag\",[\"tag\"]]}", "tag"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":[\"tag\",{\"a\":\"tag\"}]}", "tag"), CLAIMS_E_NOT_STRING);
    expect_failure(t, look("{\"aud\":[null]}", "tag"), CLAIMS_E_NOT_STRING);
}

static void t_members_after_the_array_are_still_read(ctest_t *t) {
    expect_found(t, look("{\"aud\":[\"x\"],\"z\":\"tag\",\"w\":[\"tag\"]}", "tag"), false);
    expect_failure(t, look("{\"aud\":[\"tag\"],\"aud\":\"tag\"}", "tag"), CLAIMS_E_TWICE);
    expect_found(t, look("{\"aud\":[\"tag\"],\"n\":[[1],{\"aud\":2}]}", "tag"), true);
}

static void t_member_twice_is_twice(ctest_t *t) {
    expect_failure(t, look("{\"aud\":\"tag\",\"aud\":\"tag\"}", "tag"), CLAIMS_E_TWICE);
    expect_failure(t, look("{\"aud\":1,\"aud\":\"tag\"}", "tag"), CLAIMS_E_TWICE);
}

static void t_absent_or_nested_member_is_missing(ctest_t *t) {
    expect_failure(t, look("{\"iss\":\"tag\"}", "tag"), CLAIMS_E_MISSING);
    expect_failure(t, look("{\"a\":{\"aud\":\"tag\"}}", "tag"), CLAIMS_E_MISSING);
    expect_failure(t, look("{\"a\":[\"aud\",\"tag\"]}", "tag"), CLAIMS_E_MISSING);
}

static void t_member_in_the_header_is_found(ctest_t *t) {
    core_str_t token = tk_token(tk_s("{\"alg\":\"RS256\",\"aud\":[\"h\"]}"), tk_s("{\"aud\":\"p\"}"));
    expect_found(t, look_in(token, CLAIMS_HEADER, "aud", tk_s("h")), true);
    expect_found(t, look_in(token, CLAIMS_PAYLOAD, "aud", tk_s("h")), false);
}

static void t_json_shape_and_base64_errors_come_first(ctest_t *t) {
    expect_failure(t, look("[\"tag\"]", "tag"), CLAIMS_E_JSON);
    expect_failure(t, look("{\"aud\":[\"tag\"]", "tag"), CLAIMS_E_JSON);
    expect_failure(t, look("{\"aud\":[\"tag\",]}", "tag"), CLAIMS_E_JSON);
    expect_failure(t, look_in(tk_s("e30.e30"), CLAIMS_PAYLOAD, "aud", tk_s("tag")), CLAIMS_E_SHAPE);
    expect_failure(t, look_in(tk_s("e30.Zh.c2ln"), CLAIMS_PAYLOAD, "aud", tk_s("tag")), CLAIMS_E_BASE64);
}

static claims_rc_t call_with(core_str_t name, core_str_t value, void *scratch, size_t cap, bool *found) {
    return claims_has_string(tk_example(), CLAIMS_PAYLOAD, name, value, scratch, cap, found);
}

static void t_invalid_arguments_are_refused_and_found_is_cleared(ctest_t *t) {
    core_str_t aud = tk_s("aud");
    core_str_t tag = tk_s("tag");
    g_found = true;
    CHECK_EQ_I64(t, call_with(aud, (core_str_t){NULL, 2}, g_scratch, CLAIMS_SCRATCH_BYTES, &g_found), CLAIMS_E_ARG);
    CHECK_EQ_U64(t, g_found, false);
    g_found = true;
    CHECK_EQ_I64(t, call_with(aud, tag, NULL, CLAIMS_SCRATCH_BYTES, &g_found), CLAIMS_E_ARG);
    CHECK_EQ_U64(t, g_found, false);
    CHECK_EQ_I64(t, call_with(aud, tag, g_scratch, CLAIMS_SCRATCH_BYTES - 1, &g_found), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(aud, tag, g_scratch, CLAIMS_SCRATCH_BYTES, NULL), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(tk_s(""), tag, g_scratch, CLAIMS_SCRATCH_BYTES, &g_found), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, claims_has_string(tk_example(), (claims_segment_t)2, aud, tag, g_scratch, CLAIMS_SCRATCH_BYTES,
                                      &g_found),
                 CLAIMS_E_ARG);
}

static void t_scratch_is_not_written_past_the_constant(ctest_t *t) {
    g_scratch[CLAIMS_SCRATCH_BYTES] = CANARY;
    expect_found(t, look("{\"aud\":[\"a\",\"tag\"]}", "tag"), true);
    CHECK_EQ_U64(t, g_scratch[CLAIMS_SCRATCH_BYTES], CANARY);
}

CTEST_SUITE("claims_has_string", {"string_value_is_found_only_when_equal", t_string_value_is_found_only_when_equal},
            {"array_value_is_found_at_first_and_last_element", t_array_value_is_found_at_first_and_last_element},
            {"array_without_the_value_is_not_found", t_array_without_the_value_is_not_found},
            {"value_is_compared_after_unescaping", t_value_is_compared_after_unescaping},
            {"empty_value_matches_only_an_empty_string", t_empty_value_matches_only_an_empty_string},
            {"value_that_is_neither_string_nor_list_of_strings_is_not_string",
             t_value_that_is_neither_string_nor_list_of_strings_is_not_string},
            {"array_holding_anything_but_strings_is_not_string", t_array_holding_anything_but_strings_is_not_string},
            {"members_after_the_array_are_still_read", t_members_after_the_array_are_still_read},
            {"member_twice_is_twice", t_member_twice_is_twice},
            {"absent_or_nested_member_is_missing", t_absent_or_nested_member_is_missing},
            {"member_in_the_header_is_found", t_member_in_the_header_is_found},
            {"json_shape_and_base64_errors_come_first", t_json_shape_and_base64_errors_come_first},
            {"invalid_arguments_are_refused_and_found_is_cleared",
             t_invalid_arguments_are_refused_and_found_is_cleared},
            {"scratch_is_not_written_past_the_constant", t_scratch_is_not_written_past_the_constant})
