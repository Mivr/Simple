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
core_str_t tk_nested(size_t arrays);

enum { CANARY = 0x5A, NESTED_ROOT_AND_64 = 64, SOME_TIME = 1764964800 };

static const int64_t k_unset = -77;

static uint8_t g_scratch[CLAIMS_SCRATCH_BYTES + 1];
static int64_t g_value;

static claims_rc_t read_member(core_str_t token, claims_segment_t segment, const char *name) {
    g_value = k_unset;
    return claims_i64(token, segment, tk_s(name), g_scratch, CLAIMS_SCRATCH_BYTES, &g_value);
}

static claims_rc_t read_payload(const char *payload, const char *name) {
    return read_member(tk_with_payload(payload), CLAIMS_PAYLOAD, name);
}

static void expect_value(ctest_t *t, claims_rc_t rc, int64_t want) {
    CHECK_EQ_I64(t, rc, CLAIMS_OK);
    CHECK_EQ_I64(t, g_value, want);
}

static void expect_failure(ctest_t *t, claims_rc_t rc, claims_rc_t want) {
    CHECK_EQ_I64(t, rc, want);
    CHECK_EQ_I64(t, g_value, 0);
}

static void t_integer_member_is_read_from_the_payload(ctest_t *t) {
    expect_value(t, read_payload("{\"exp\":1764964800,\"nbf\":1764961200}", "exp"), SOME_TIME);
    expect_value(t, read_payload("{\"exp\":1764964800,\"nbf\":1764961200}", "nbf"), SOME_TIME - 3600);
    expect_value(t, read_payload("{\"exp\":0}", "exp"), 0);
}

static void t_integer_member_is_read_from_the_header(ctest_t *t) {
    core_str_t token = tk_token(tk_s("{\"alg\":\"RS256\",\"v\":7}"), tk_s("{\"v\":8}"));
    expect_value(t, read_member(token, CLAIMS_HEADER, "v"), 7);
    expect_value(t, read_member(token, CLAIMS_PAYLOAD, "v"), 8);
}

static void t_int64_max_is_read_and_one_above_is_not_an_integer(ctest_t *t) {
    expect_value(t, read_payload("{\"exp\":9223372036854775807}", "exp"), INT64_MAX);
    expect_failure(t, read_payload("{\"exp\":9223372036854775808}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":10000000000000000000}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":99999999999999999999999}", "exp"), CLAIMS_E_NOT_INTEGER);
}

static void t_negative_integers_are_read_down_to_int64_min(ctest_t *t) {
    expect_value(t, read_payload("{\"exp\":-1}", "exp"), -1);
    expect_value(t, read_payload("{\"exp\":-9223372036854775808}", "exp"), INT64_MIN);
    expect_failure(t, read_payload("{\"exp\":-9223372036854775809}", "exp"), CLAIMS_E_NOT_INTEGER);
}

static void t_minus_zero_is_zero(ctest_t *t) { expect_value(t, read_payload("{\"exp\":-0}", "exp"), 0); }

static void t_leading_zero_is_a_json_error(ctest_t *t) {
    expect_failure(t, read_payload("{\"exp\":01}", "exp"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"exp\":-01}", "exp"), CLAIMS_E_JSON);
}

static void t_fraction_and_exponent_are_not_integers(ctest_t *t) {
    expect_failure(t, read_payload("{\"exp\":1.0}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":1e3}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":1E3}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":1.764964800e9}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":-0.5}", "exp"), CLAIMS_E_NOT_INTEGER);
}

static void t_values_that_are_not_numbers_are_not_integers(ctest_t *t) {
    expect_failure(t, read_payload("{\"exp\":\"1\"}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":\"1764964800\"}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":null}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":true}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":[1]}", "exp"), CLAIMS_E_NOT_INTEGER);
    expect_failure(t, read_payload("{\"exp\":{\"v\":1}}", "exp"), CLAIMS_E_NOT_INTEGER);
}

static void t_member_twice_is_twice_before_any_value_check(ctest_t *t) {
    expect_failure(t, read_payload("{\"exp\":1,\"exp\":1}", "exp"), CLAIMS_E_TWICE);
    expect_failure(t, read_payload("{\"exp\":1.5,\"\\u0065xp\":2}", "exp"), CLAIMS_E_TWICE);
}

static void t_absent_or_nested_member_is_missing(ctest_t *t) {
    expect_failure(t, read_payload("{\"iat\":1}", "exp"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{\"a\":{\"exp\":1}}", "exp"), CLAIMS_E_MISSING);
    expect_failure(t, read_payload("{\"a\":[{\"exp\":1}]}", "exp"), CLAIMS_E_MISSING);
    expect_value(t, read_payload("{\"a\":{\"exp\":1},\"exp\":2}", "exp"), 2);
}

static void t_payload_that_is_not_one_object_is_a_json_error(ctest_t *t) {
    expect_failure(t, read_payload("[{\"exp\":1}]", "exp"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"exp\":1} 2", "exp"), CLAIMS_E_JSON);
    expect_failure(t, read_payload("{\"exp\":1,\"n\":tru}", "exp"), CLAIMS_E_JSON);
    expect_failure(t, read_member(tk_nested(NESTED_ROOT_AND_64), CLAIMS_PAYLOAD, "exp"), CLAIMS_E_JSON);
}

static void t_shape_and_base64_errors_come_first(ctest_t *t) {
    expect_failure(t, read_member(tk_s("e30.e30"), CLAIMS_PAYLOAD, "exp"), CLAIMS_E_SHAPE);
    expect_failure(t, read_member(tk_s("e30.Zh.c2ln"), CLAIMS_PAYLOAD, "exp"), CLAIMS_E_BASE64);
    expect_failure(t, read_member((core_str_t){NULL, 4}, CLAIMS_PAYLOAD, "exp"), CLAIMS_E_ARG);
}

static claims_rc_t call_with(claims_segment_t segment, core_str_t name, void *scratch, size_t cap, int64_t *out) {
    return claims_i64(tk_example(), segment, name, scratch, cap, out);
}

static void t_invalid_arguments_are_refused_and_out_is_zeroed(ctest_t *t) {
    core_str_t exp = tk_s("exp");
    g_value = k_unset;
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, exp, NULL, CLAIMS_SCRATCH_BYTES, &g_value), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, g_value, 0);
    g_value = k_unset;
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, exp, g_scratch, CLAIMS_SCRATCH_BYTES - 1, &g_value), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, g_value, 0);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, exp, g_scratch, CLAIMS_SCRATCH_BYTES, NULL), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with((claims_segment_t)2, exp, g_scratch, CLAIMS_SCRATCH_BYTES, &g_value), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, tk_s(""), g_scratch, CLAIMS_SCRATCH_BYTES, &g_value), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, call_with(CLAIMS_PAYLOAD, (core_str_t){NULL, 3}, g_scratch, CLAIMS_SCRATCH_BYTES, &g_value),
                 CLAIMS_E_ARG);
}

static void t_scratch_is_not_written_past_the_constant(ctest_t *t) {
    g_scratch[CLAIMS_SCRATCH_BYTES] = CANARY;
    expect_value(t, read_payload("{\"exp\":42}", "exp"), 42);
    CHECK_EQ_U64(t, g_scratch[CLAIMS_SCRATCH_BYTES], CANARY);
}

CTEST_SUITE("claims_i64", {"integer_member_is_read_from_the_payload", t_integer_member_is_read_from_the_payload},
            {"integer_member_is_read_from_the_header", t_integer_member_is_read_from_the_header},
            {"int64_max_is_read_and_one_above_is_not_an_integer",
             t_int64_max_is_read_and_one_above_is_not_an_integer},
            {"negative_integers_are_read_down_to_int64_min", t_negative_integers_are_read_down_to_int64_min},
            {"minus_zero_is_zero", t_minus_zero_is_zero},
            {"leading_zero_is_a_json_error", t_leading_zero_is_a_json_error},
            {"fraction_and_exponent_are_not_integers", t_fraction_and_exponent_are_not_integers},
            {"values_that_are_not_numbers_are_not_integers", t_values_that_are_not_numbers_are_not_integers},
            {"member_twice_is_twice_before_any_value_check", t_member_twice_is_twice_before_any_value_check},
            {"absent_or_nested_member_is_missing", t_absent_or_nested_member_is_missing},
            {"payload_that_is_not_one_object_is_a_json_error", t_payload_that_is_not_one_object_is_a_json_error},
            {"shape_and_base64_errors_come_first", t_shape_and_base64_errors_come_first},
            {"invalid_arguments_are_refused_and_out_is_zeroed", t_invalid_arguments_are_refused_and_out_is_zeroed},
            {"scratch_is_not_written_past_the_constant", t_scratch_is_not_written_past_the_constant})
