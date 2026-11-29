#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

static const uint8_t some_signature[] = {0x01, 0x02, 0x03, 0x04};

static void check_is(ctest_t *t, tkfx_token_t id, tokencheck_verdict_t expected) {
    CHECK_EQ_STR(t, tokencheck_word(tkfx_check_id(id)), tokencheck_word(expected));
}

static void check_built(ctest_t *t, const char *header, tokencheck_verdict_t expected) {
    tkfx_build(header, "{\"iss\":\"https://club-team.example.net\"}", some_signature, sizeof some_signature);
    CHECK_EQ_STR(t, tokencheck_word(tkfx_check_edit()), tokencheck_word(expected));
}

static void t_alg_none_with_an_empty_signature_is_shape(ctest_t *t) { check_is(t, TKFX_ALG_NONE_EMPTY, TOKENCHECK_E_SHAPE); }

static void t_alg_none_with_a_signature_is_alg(ctest_t *t) { check_is(t, TKFX_ALG_NONE, TOKENCHECK_E_ALG); }

static void t_hs256_keyed_with_the_public_key_is_alg(ctest_t *t) {
    check_is(t, TKFX_ALG_HS256_PEM, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_HS256_N, TOKENCHECK_E_ALG);
}

static void t_other_algorithms_are_alg_even_with_a_valid_rs256_signature(ctest_t *t) {
    check_is(t, TKFX_ALG_RS384, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_PS256, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_ES256, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_LOWER, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_SPACE, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_NUL, TOKENCHECK_E_ALG);
}

static void t_alg_missing_or_not_a_string_is_alg(ctest_t *t) {
    check_is(t, TKFX_ALG_MISSING, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_NUMBER, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_ARRAY, TOKENCHECK_E_ALG);
    check_is(t, TKFX_ALG_NULL, TOKENCHECK_E_ALG);
    check_built(t, "{\"alg\":\"RS256RS256RS256\",\"kid\":\"5c1f0e7a\"}", TOKENCHECK_E_ALG);
    check_built(t, "{\"alg\":\"\",\"kid\":\"5c1f0e7a\"}", TOKENCHECK_E_ALG);
    check_built(t, "{\"x\":{\"alg\":\"RS256\"},\"kid\":\"5c1f0e7a\"}", TOKENCHECK_E_ALG);
}

static void t_alg_twice_is_shape_also_when_spelt_with_an_escape(ctest_t *t) {
    check_is(t, TKFX_HDR_ALG_TWICE, TOKENCHECK_E_SHAPE);
    check_is(t, TKFX_HDR_ALG_TWICE_ESCAPED, TOKENCHECK_E_SHAPE);
}

static void t_a_crit_member_of_any_value_is_shape(ctest_t *t) {
    check_is(t, TKFX_HDR_CRIT, TOKENCHECK_E_SHAPE);
    check_is(t, TKFX_HDR_CRIT_EMPTY, TOKENCHECK_E_SHAPE);
    check_is(t, TKFX_HDR_CRIT_OBJECT, TOKENCHECK_E_SHAPE);
    check_built(t, "{\"alg\":\"none\",\"crit\":null}", TOKENCHECK_E_SHAPE);
    check_built(t, "{\"alg\":\"RS256\",\"crit\":[\"b64\"],\"crit\":[]}", TOKENCHECK_E_SHAPE);
}

static void t_a_header_that_is_not_one_json_object_is_shape(ctest_t *t) {
    check_is(t, TKFX_HDR_NOT_JSON, TOKENCHECK_E_SHAPE);
    check_is(t, TKFX_HDR_ARRAY, TOKENCHECK_E_SHAPE);
    check_is(t, TKFX_HDR_TRAILING, TOKENCHECK_E_SHAPE);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f0e7a\"", TOKENCHECK_E_SHAPE);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"\xff\"}", TOKENCHECK_E_SHAPE);
}

static void t_a_header_that_is_not_base64url_is_shape(ctest_t *t) {
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_HEADER, tkfx_view("eyJhbGciOiJSUzI1NiJ9A"));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
    tkfx_replace(TKFX_HEADER, tkfx_view("eyJhbGciOiJSUzI1NiJ9AB"));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
}

static void t_a_kid_missing_twice_or_not_a_string_is_kid_bad(ctest_t *t) {
    check_is(t, TKFX_KID_MISSING, TOKENCHECK_E_KID_BAD);
    check_is(t, TKFX_KID_TWICE, TOKENCHECK_E_KID_BAD);
    check_is(t, TKFX_KID_NUMBER, TOKENCHECK_E_KID_BAD);
}

static void t_a_kid_empty_with_a_space_or_of_129_bytes_is_kid_bad(ctest_t *t) {
    check_is(t, TKFX_KID_EMPTY, TOKENCHECK_E_KID_BAD);
    check_is(t, TKFX_KID_SPACE, TOKENCHECK_E_KID_BAD);
    check_is(t, TKFX_KID_129, TOKENCHECK_E_KID_BAD);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f\\u007f\"}", TOKENCHECK_E_KID_BAD);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f\\u00e9\"}", TOKENCHECK_E_KID_BAD);
}

static void t_a_kid_that_is_not_in_the_store_is_kid_unknown(ctest_t *t) {
    check_is(t, TKFX_KID_UNKNOWN_BAD_ISS, TOKENCHECK_E_KID_UNKNOWN);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f0e7\"}", TOKENCHECK_E_KID_UNKNOWN);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5C1F0E7A\"}", TOKENCHECK_E_KID_UNKNOWN);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f0e7a0\"}", TOKENCHECK_E_KID_UNKNOWN);
}

static void t_an_escaped_kid_is_compared_after_unescaping(ctest_t *t) {
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f\\u00300e7a\"}", TOKENCHECK_E_KID_UNKNOWN);
    check_built(t, "{\"alg\":\"RS256\",\"kid\":\"5c1f\\u0030e7a\"}", TOKENCHECK_E_SIGNATURE);
}

CTEST_SUITE("tokencheck_header", {"alg_none_with_an_empty_signature_is_shape", t_alg_none_with_an_empty_signature_is_shape},
            {"alg_none_with_a_signature_is_alg", t_alg_none_with_a_signature_is_alg},
            {"hs256_keyed_with_the_public_key_is_alg", t_hs256_keyed_with_the_public_key_is_alg},
            {"other_algorithms_are_alg_even_with_a_valid_rs256_signature",
             t_other_algorithms_are_alg_even_with_a_valid_rs256_signature},
            {"alg_missing_or_not_a_string_is_alg", t_alg_missing_or_not_a_string_is_alg},
            {"alg_twice_is_shape_also_when_spelt_with_an_escape", t_alg_twice_is_shape_also_when_spelt_with_an_escape},
            {"a_crit_member_of_any_value_is_shape", t_a_crit_member_of_any_value_is_shape},
            {"a_header_that_is_not_one_json_object_is_shape", t_a_header_that_is_not_one_json_object_is_shape},
            {"a_header_that_is_not_base64url_is_shape", t_a_header_that_is_not_base64url_is_shape},
            {"a_kid_missing_twice_or_not_a_string_is_kid_bad", t_a_kid_missing_twice_or_not_a_string_is_kid_bad},
            {"a_kid_empty_with_a_space_or_of_129_bytes_is_kid_bad", t_a_kid_empty_with_a_space_or_of_129_bytes_is_kid_bad},
            {"a_kid_that_is_not_in_the_store_is_kid_unknown", t_a_kid_that_is_not_in_the_store_is_kid_unknown},
            {"an_escaped_kid_is_compared_after_unescaping", t_an_escaped_kid_is_compared_after_unescaping})
