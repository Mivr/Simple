#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

static tokencheck_verdict_t appended(tkfx_token_t id, core_str_t tail) {
    tkfx_begin(id);
    tkfx_append(tail);
    return tkfx_check_edit();
}

static tokencheck_verdict_t with_byte(tkfx_token_t id, size_t at, char c) {
    tkfx_begin(id);
    tkfx_set_byte(at, c);
    return tkfx_check_edit();
}

static size_t first_of_signature(tkfx_token_t id) {
    return tkfx_token(id).len - tkfx_segment(id, TKFX_SIGNATURE).len;
}

static void t_a_token_of_8193_bytes_is_shape_even_when_signed(ctest_t *t) {
    CHECK_EQ_U64(t, tkfx_token(TKFX_BIG_8193).len, CLAIMS_TOKEN_MAX + 1);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_BIG_8193), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, appended(TKFX_OK_8192, tkfx_view("A")), TOKENCHECK_E_SHAPE);
}

static void t_an_empty_or_dotless_token_is_shape(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check(tkfx_view(""), TKFX_NOW), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check((core_str_t){NULL, 0}, TKFX_NOW), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check((core_str_t){NULL, 3}, TKFX_NOW), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check(tkfx_view("abc"), TKFX_NOW), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check(tkfx_view(".."), TKFX_NOW), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check(tkfx_segment(TKFX_OK_2048, TKFX_SIGNATURE), TKFX_NOW), TOKENCHECK_E_SHAPE);
}

static void t_an_empty_header_payload_or_signature_is_shape(ctest_t *t) {
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_HEADER, tkfx_view(""));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_PAYLOAD, tkfx_view(""));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_SIGNATURE, tkfx_view(""));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
}

static void t_base64_padding_in_any_segment_is_shape(ctest_t *t) {
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view("=")), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view("==")), TOKENCHECK_E_SHAPE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_HEADER, tkfx_view("eyJhbGciOiJSUzI1NiJ9=="));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_PAYLOAD, tkfx_view("e30="));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
}

static void t_characters_of_the_standard_alphabet_are_shape(ctest_t *t) {
    size_t sig = first_of_signature(TKFX_OK_2048);
    CHECK_EQ_I64(t, with_byte(TKFX_OK_2048, sig, '+'), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, with_byte(TKFX_OK_2048, sig, '/'), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, with_byte(TKFX_OK_2048, 0, '+'), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, with_byte(TKFX_OK_2048, 0, '/'), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, with_byte(TKFX_OK_2048, sig, tkfx_token(TKFX_OK_2048).ptr[sig] == '-' ? '_' : '-'),
                 TOKENCHECK_E_SIGNATURE);
}

static void t_trailing_characters_after_the_signature_are_signature(ctest_t *t) {
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view("A")), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view("AA")), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view("AAAA")), TOKENCHECK_E_SIGNATURE);
}

static void t_trailing_bytes_outside_base64url_or_a_third_dot_are_shape(ctest_t *t) {
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view(".")), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view(".AAAA")), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view(" ")), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_view("\r\n")), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, (core_str_t){"\0", 1}), TOKENCHECK_E_SHAPE);
}

static tokencheck_verdict_t prefixed(const char *prefix) {
    tkfx_begin(TKFX_OK_2048);
    tkfx_truncate(0);
    tkfx_append(tkfx_view(prefix));
    tkfx_append(tkfx_token(TKFX_OK_2048));
    return tkfx_check_edit();
}

static void t_a_prefix_before_the_token_is_shape(ctest_t *t) {
    CHECK_EQ_I64(t, prefixed(" "), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, prefixed("Bearer "), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, prefixed("."), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, prefixed(""), TOKENCHECK_OK);
}

static void t_a_valid_token_twice_joined_by_a_dot_is_shape(ctest_t *t) {
    CHECK_EQ_I64(t, appended(TKFX_OK_2048, tkfx_token(TKFX_OK_2048)), TOKENCHECK_E_SHAPE);
}

CTEST_SUITE("tokencheck_shape", {"a_token_of_8193_bytes_is_shape_even_when_signed", t_a_token_of_8193_bytes_is_shape_even_when_signed},
            {"an_empty_or_dotless_token_is_shape", t_an_empty_or_dotless_token_is_shape},
            {"an_empty_header_payload_or_signature_is_shape", t_an_empty_header_payload_or_signature_is_shape},
            {"base64_padding_in_any_segment_is_shape", t_base64_padding_in_any_segment_is_shape},
            {"characters_of_the_standard_alphabet_are_shape", t_characters_of_the_standard_alphabet_are_shape},
            {"trailing_characters_after_the_signature_are_signature",
             t_trailing_characters_after_the_signature_are_signature},
            {"trailing_bytes_outside_base64url_or_a_third_dot_are_shape",
             t_trailing_bytes_outside_base64url_or_a_third_dot_are_shape},
            {"a_prefix_before_the_token_is_shape", t_a_prefix_before_the_token_is_shape},
            {"a_valid_token_twice_joined_by_a_dot_is_shape", t_a_valid_token_twice_joined_by_a_dot_is_shape})
