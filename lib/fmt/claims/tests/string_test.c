#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"

core_str_t tk_s(const char *text);
core_str_t tk_encode(core_str_t bytes, char *out, size_t cap);
core_str_t tk_token(core_str_t header, core_str_t payload);
core_str_t tk_example(void);
core_str_t tk_with_payload(const char *payload);
core_str_t tk_nested(size_t arrays);

enum {
    OUT_ROOM = 64,
    CANARY = 0x5A,
    NESTED_ROOT_AND_63 = 63,
    NESTED_ROOT_AND_64 = 64,
    BIGGEST_PAYLOAD = 6140
};

static uint8_t g_scratch[CLAIMS_SCRATCH_BYTES + 1];
static char g_out[OUT_ROOM + 1];
static size_t g_len;
static char g_big_payload[CLAIMS_SEGMENT_MAX];
static char g_big_token[CLAIMS_TOKEN_MAX + 1];

static claims_rc_t read_with_cap(core_str_t token, claims_segment_t segment, const char *name, size_t cap) {
    memset(g_out, CANARY, sizeof g_out);
    g_len = SIZE_MAX;
    return claims_string(token, segment, tk_s(name), g_scratch, CLAIMS_SCRATCH_BYTES, g_out, cap, &g_len);
}

static claims_rc_t read_member(core_str_t token, claims_segment_t segment, const char *name) {
    return read_with_cap(token, segment, name, OUT_ROOM);
}

static claims_rc_t read_payload(const char *payload, const char *name) {
    return read_member(tk_with_payload(payload), CLAIMS_PAYLOAD, name);
}

static void expect_value(ctest_t *t, claims_rc_t rc, const char *want) {
    CHECK_EQ_I64(t, rc, CLAIMS_OK);
    CHECK_EQ_MEM(t, g_out, g_len, want, strlen(want));
    CHECK_EQ_U64(t, g_out[g_len], 0);
}

static void expect_failure(ctest_t *t, claims_rc_t rc, claims_rc_t want) {
    CHECK_EQ_I64(t, rc, want);
    CHECK_EQ_U64(t, g_len, 0);
}

static void t_member_is_found_in_the_payload(ctest_t *t) {
    expect_value(t, read_member(tk_example(), CLAIMS_PAYLOAD, "email"), "ana@example.org");
    expect_value(t, read_member(tk_example(), CLAIMS_PAYLOAD, "iss"), "https://team.example.org");
}

static void t_member_is_found_in_the_header(ctest_t *t) {
    expect_value(t, read_member(tk_example(), CLAIMS_HEADER, "kid"), "k1");
    expect_value(t, read_member(tk_example(), CLAIMS_HEADER, "alg"), "RS256");
    expect_failure(t, read_member(tk_example(), CLAIMS_HEADER, "email"), CLAIMS_E_MISSING);
}

static void t_escaped_key_and_value_are_unescaped(ctest_t *t) {
    expect_value(t, read_payload("{\"\\u0065mail\":\"ana\\u0040example.org\"}", "email"), "ana@example.org");
    expect_value(t, read_payload("{\"n\":\"caf\\u00e9 \\\"x\\\"\\n\"}", "n"), "caf\xc3\xa9 \"x\"\n");
}

static void t_value_may_hold_a_nul_byte(ctest_t *t) {
    CHECK_EQ_I64(t, read_payload("{\"sub\":\"a\\u0000b\"}", "sub"), CLAIMS_OK);
    CHECK_EQ_MEM(t, g_out, g_len, "a\0b", 3);
    CHECK_EQ_U64(t, g_out[3], 0);
    expect_value(t, read_payload("{\"sub\":\"\"}", "sub"), "");
}

static void t_absent_member_is_missing(ctest_t *t) {
    expect_failure(t, read_payload("{\"iss\":\"x\"}", "email"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{}", "email"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{\"Email\":\"x\",\"emai\":\"y\"}", "email"), CLAIMS_E_MISSING);
}

static void t_member_of_a_nested_object_is_missing(ctest_t *t) {
    expect_failure(t, read_payload("{\"a\":{\"email\":\"x\"}}", "email"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{\"a\":[{\"email\":\"x\"}]}", "email"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{\"a\":[\"email\",\"x\"]}", "email"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{\"a\":\"email\"}", "email"), CLAIMS_E_MISSING);
    expect_value(t, read_payload("{\"a\":{\"email\":\"x\"},\"email\":\"y\"}", "email"), "y");
}

static void t_member_twice_is_twice(ctest_t *t) {
    expect_failure(t, read_payload("{\"email\":\"a\",\"email\":\"a\"}", "email"), CLAIMS_E_TWICE);
    expect_failure(t, read_payload("{\"email\":\"a\",\"x\":1,\"\\u0065mail\":\"b\"}", "email"), CLAIMS_E_TWICE);
    expect_failure(t, read_payload("{\"email\":1,\"email\":\"a\"}", "email"), CLAIMS_E_TWICE);
    core_str_t long_then_short = tk_with_payload("{\"email\":\"long\",\"email\":\"a\"}");
    expect_failure(t, read_with_cap(long_then_short, CLAIMS_PAYLOAD, "email", 2), CLAIMS_E_TWICE);
    CHECK_EQ_U64(t, g_out[0], 0);
}

static void t_value_that_is_not_a_string_is_not_string(ctest_t *t) {
    expect_failure(t, read_payload("{\"email\":42}", "email"), CLAIMS_E_NOT_STRING);
    expect_failure(t, read_payload("{\"email\":null}", "email"), CLAIMS_E_NOT_STRING);
    expect_failure(t, read_payload("{\"email\":{\"v\":\"x\"}}", "email"), CLAIMS_E_NOT_STRING);
    expect_failure(t, read_payload("{\"email\":[\"x\"]}", "email"), CLAIMS_E_NOT_STRING);
    expect_failure(t, read_payload("{\"email\":true}", "email"), CLAIMS_E_NOT_STRING);
}

static void t_payload_that_is_not_one_object_is_a_json_error(ctest_t *t) {
    expect_failure(t, read_payload("[{\"email\":\"x\"}]", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("\"email\"", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload(" ", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"x\"", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"x\",}", "email"), CLAIMS_E_JSON);
}

static void t_trailing_bytes_are_a_json_error(ctest_t *t) {
    expect_failure(t, read_payload("{\"email\":\"x\"} x", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"x\"}{}", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"x\",\"email\":\"y\"} 1", "email"), CLAIMS_E_JSON);
    expect_value(t, read_payload(" \t{\"email\":\"x\"}\r\n ", "email"), "x");
}

static void t_invalid_utf8_is_a_json_error(ctest_t *t) {
    expect_failure(t, read_payload("{\"email\":\"\xc3\"}", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"x\",\"n\":\"\xed\xa0\x80\"}", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"\\ud800\"}", "email"), CLAIMS_E_JSON);
    CHECK_EQ_U64(t, g_out[0], 0);
}

static void t_depth_64_is_read_and_65_is_a_json_error(ctest_t *t) {
    expect_value(t, read_member(tk_nested(NESTED_ROOT_AND_63), CLAIMS_PAYLOAD, "email"), "deep@example.org");
    expect_failure(t, read_member(tk_nested(NESTED_ROOT_AND_64), CLAIMS_PAYLOAD, "email"), CLAIMS_E_JSON);
}

static void t_cap_of_len_plus_one_is_enough(ctest_t *t) {
    expect_value(t, read_with_cap(tk_example(), CLAIMS_PAYLOAD, "email", 16), "ana@example.org");
    CHECK_EQ_U64(t, (uint8_t)g_out[16], CANARY);
    expect_value(t, read_with_cap(tk_with_payload("{\"n\":\"\"}"), CLAIMS_PAYLOAD, "n", 1), "");
}

static void t_cap_of_len_is_too_small(ctest_t *t) {
    expect_failure(t, read_with_cap(tk_example(), CLAIMS_PAYLOAD, "email", 15), CLAIMS_E_TOO_SMALL);
    CHECK_EQ_U64(t, g_out[0], 0);
    CHECK_EQ_U64(t, (uint8_t)g_out[15], CANARY);
}

static void t_json_error_after_the_value_wins_over_the_value(ctest_t *t) {
    expect_failure(t, read_payload("{\"email\":\"x\",\"n\":tru}", "email"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"email\":\"x\",\"n\":01}", "email"), CLAIMS_E_JSON);
    CHECK_EQ_U64(t, g_out[0], 0);
}

static core_str_t biggest_token(void) {
    core_str_t head = tk_s("{\"email\":\"big@example.org\",\"pad\":\"");
    size_t end = head.len;
    size_t token_len;
    memcpy(g_big_payload, head.ptr, head.len);
    memset(g_big_payload + end, 'p', BIGGEST_PAYLOAD - 2 - end);
    end = BIGGEST_PAYLOAD - 2;
    g_big_payload[end++] = '"';
    g_big_payload[end++] = '}';
    memcpy(g_big_token, "e30.", 4);
    token_len = 4 + tk_encode((core_str_t){g_big_payload, end}, g_big_token + 4, sizeof g_big_token - 4).len;
    g_big_token[token_len++] = '.';
    return (core_str_t){g_big_token, token_len};
}

static void t_largest_segment_a_token_can_carry_is_read(ctest_t *t) {
    core_str_t token = biggest_token();
    CHECK_EQ_U64(t, token.len, CLAIMS_TOKEN_MAX);
    expect_value(t, read_member(token, CLAIMS_PAYLOAD, "email"), "big@example.org");
    expect_failure(t, read_member(token, CLAIMS_PAYLOAD, "pad"), CLAIMS_E_TOO_SMALL);
    expect_failure(t, read_member((core_str_t){token.ptr, token.len + 1}, CLAIMS_PAYLOAD, "email"), CLAIMS_E_TOO_LONG);
}

static void t_shape_errors_come_from_split(ctest_t *t) {
    expect_failure(t, read_member(tk_s("e30.e30"), CLAIMS_PAYLOAD, "email"), CLAIMS_E_SHAPE);
    expect_failure(t, read_member(tk_s("e30.e30=.x"), CLAIMS_PAYLOAD, "email"), CLAIMS_E_SHAPE);
    expect_failure(t, read_member((core_str_t){NULL, 4}, CLAIMS_PAYLOAD, "email"), CLAIMS_E_ARG);
}

static void t_only_the_chosen_segment_is_decoded(ctest_t *t) {
    core_str_t bad_header = tk_s("e.eyJzdWIiOiJ1MSJ9.");
    expect_value(t, read_member(bad_header, CLAIMS_PAYLOAD, "sub"), "u1");
    expect_failure(t, read_member(bad_header, CLAIMS_HEADER, "sub"), CLAIMS_E_BASE64);
    expect_failure(t, read_member(tk_s("e30.Zh.c2ln"), CLAIMS_PAYLOAD, "sub"), CLAIMS_E_BASE64);
}

static void t_scratch_one_byte_below_the_constant_is_refused(ctest_t *t) {
    g_len = SIZE_MAX;
    CHECK_EQ_I64(t, claims_string(tk_example(), CLAIMS_PAYLOAD, tk_s("email"), g_scratch, CLAIMS_SCRATCH_BYTES - 1,
                                  g_out, OUT_ROOM, &g_len),
                 CLAIMS_E_ARG);
    CHECK_EQ_U64(t, g_len, 0);
}

static void t_scratch_is_not_written_past_the_constant(ctest_t *t) {
    g_scratch[CLAIMS_SCRATCH_BYTES] = CANARY;
    expect_value(t, read_member(biggest_token(), CLAIMS_PAYLOAD, "email"), "big@example.org");
    CHECK_EQ_U64(t, g_scratch[CLAIMS_SCRATCH_BYTES], CANARY);
}

static claims_rc_t call_with(claims_segment_t segment, core_str_t name, char *out, size_t cap, size_t *len) {
    return claims_string(tk_example(), segment, name, g_scratch, CLAIMS_SCRATCH_BYTES, out, cap, len);
}

static void t_invalid_arguments_are_refused_and_len_is_zeroed(ctest_t *t) {
    core_str_t email = tk_s("email");
    g_len = SIZE_MAX;
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, email, NULL, OUT_ROOM, &g_len), CLAIMS_E_ARG);
    CHECK_EQ_U64(t, g_len, 0);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, email, g_out, OUT_ROOM, NULL), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, email, g_out, 0, &g_len), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with((claims_segment_t)2, email, g_out, OUT_ROOM, &g_len), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, tk_s(""), g_out, OUT_ROOM, &g_len), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, (core_str_t){NULL, 0}, g_out, OUT_ROOM, &g_len), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, (core_str_t){NULL, 5}, g_out, OUT_ROOM, &g_len), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, claims_string(tk_example(), CLAIMS_PAYLOAD, email, NULL, CLAIMS_SCRATCH_BYTES, g_out, OUT_ROOM,
                                  &g_len),
                 CLAIMS_E_ARG);
}

CTEST_SUITE("claims_string", {"member_is_found_in_the_payload", t_member_is_found_in_the_payload},
            {"member_is_found_in_the_header", t_member_is_found_in_the_header},
            {"escaped_key_and_value_are_unescaped", t_escaped_key_and_value_are_unescaped},
            {"value_may_hold_a_nul_byte", t_value_may_hold_a_nul_byte},
            {"absent_member_is_missing", t_absent_member_is_missing},
            {"member_of_a_nested_object_is_missing", t_member_of_a_nested_object_is_missing},
            {"member_twice_is_twice", t_member_twice_is_twice},
            {"value_that_is_not_a_string_is_not_string", t_value_that_is_not_a_string_is_not_string},
            {"payload_that_is_not_one_object_is_a_json_error", t_payload_that_is_not_one_object_is_a_json_error},
            {"trailing_bytes_are_a_json_error", t_trailing_bytes_are_a_json_error},
            {"invalid_utf8_is_a_json_error", t_invalid_utf8_is_a_json_error},
            {"depth_64_is_read_and_65_is_a_json_error", t_depth_64_is_read_and_65_is_a_json_error},
            {"cap_of_len_plus_one_is_enough", t_cap_of_len_plus_one_is_enough},
            {"cap_of_len_is_too_small", t_cap_of_len_is_too_small},
            {"json_error_after_the_value_wins_over_the_value", t_json_error_after_the_value_wins_over_the_value},
            {"largest_segment_a_token_can_carry_is_read", t_largest_segment_a_token_can_carry_is_read},
            {"shape_errors_come_from_split", t_shape_errors_come_from_split},
            {"only_the_chosen_segment_is_decoded", t_only_the_chosen_segment_is_decoded},
            {"scratch_one_byte_below_the_constant_is_refused", t_scratch_one_byte_below_the_constant_is_refused},
            {"scratch_is_not_written_past_the_constant", t_scratch_is_not_written_past_the_constant},
            {"invalid_arguments_are_refused_and_len_is_zeroed", t_invalid_arguments_are_refused_and_len_is_zeroed})
