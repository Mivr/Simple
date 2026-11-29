#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"

enum { CANARY = 0xA5, ROOM = 16 };

static char g_text[CLAIMS_TOKEN_MAX];
static uint8_t g_segment[CLAIMS_SEGMENT_MAX + 1];

static core_str_t view_of(const char *text) { return core_str_from_cstr(text); }

static void expect_decodes_to(ctest_t *t, const char *text, const char *want) {
    uint8_t out[ROOM];
    size_t len = SIZE_MAX;
    CHECK_EQ_I64(t, claims_decode(view_of(text), out, sizeof out, &len), CLAIMS_OK);
    CHECK_EQ_MEM(t, out, len, want, strlen(want));
}

static claims_rc_t decode(const char *text) {
    uint8_t out[ROOM];
    size_t len = SIZE_MAX;
    claims_rc_t rc = claims_decode(view_of(text), out, sizeof out, &len);
    return rc == CLAIMS_OK || len == 0 ? rc : CLAIMS_E_ARG;
}

static void t_rfc_4648_vectors_decode_without_padding(ctest_t *t) {
    expect_decodes_to(t, "", "");
    expect_decodes_to(t, "Zg", "f");
    expect_decodes_to(t, "Zm8", "fo");
    expect_decodes_to(t, "Zm9v", "foo");
    expect_decodes_to(t, "Zm9vYg", "foob");
    expect_decodes_to(t, "Zm9vYmE", "fooba");
    expect_decodes_to(t, "Zm9vYmFy", "foobar");
}

static void t_dash_is_62_and_underscore_is_63(ctest_t *t) {
    expect_decodes_to(t, "----", "\xfb\xef\xbe");
    expect_decodes_to(t, "____", "\xff\xff\xff");
    expect_decodes_to(t, "-_-_", "\xfb\xff\xbf");
}

static void t_bytes_outside_the_url_alphabet_are_refused(ctest_t *t) {
    CHECK_EQ_I64(t, decode("Zg=="), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm9v="), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("+/+/"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm 9"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm.v"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm\xc3\xa9"), CLAIMS_E_BASE64);
}

static void t_length_one_more_than_a_multiple_of_four_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, decode("Z"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm9vY"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm9vYmFyZ"), CLAIMS_E_BASE64);
}

static void t_non_zero_unused_bits_are_refused(ctest_t *t) {
    CHECK_EQ_I64(t, decode("Zh"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm9"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm9vYh"), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, decode("Zm9vYmF"), CLAIMS_E_BASE64);
}

static void t_cap_exactly_the_decoded_length_is_enough(ctest_t *t) {
    uint8_t out[ROOM];
    size_t len = SIZE_MAX;
    memset(out, CANARY, sizeof out);
    CHECK_EQ_I64(t, claims_decode(view_of("Zm9vYmFy"), out, 6, &len), CLAIMS_OK);
    CHECK_EQ_MEM(t, out, len, "foobar", 6);
    CHECK_EQ_U64(t, out[6], CANARY);
}

static void t_cap_one_less_is_too_small(ctest_t *t) {
    uint8_t out[ROOM];
    size_t len = SIZE_MAX;
    memset(out, CANARY, sizeof out);
    CHECK_EQ_I64(t, claims_decode(view_of("Zm9vYmFy"), out, 5, &len), CLAIMS_E_TOO_SMALL);
    CHECK_EQ_U64(t, len, 0);
    CHECK_EQ_U64(t, out[5], CANARY);
    CHECK_EQ_I64(t, claims_decode(view_of("Zg"), NULL, 0, &len), CLAIMS_E_TOO_SMALL);
}

static void t_bad_text_is_reported_before_too_small(ctest_t *t) {
    size_t len = SIZE_MAX;
    CHECK_EQ_I64(t, claims_decode(view_of("Zh"), NULL, 0, &len), CLAIMS_E_BASE64);
    CHECK_EQ_I64(t, claims_decode(view_of("Zm9vYmFy="), NULL, 0, &len), CLAIMS_E_BASE64);
}

static void t_a_segment_of_6144_bytes_fits_the_segment_limit(ctest_t *t) {
    size_t len = 0;
    memset(g_text, 'A', sizeof g_text);
    g_text[sizeof g_text - 1] = 'w';
    g_segment[CLAIMS_SEGMENT_MAX] = CANARY;
    CHECK_EQ_I64(t, claims_decode((core_str_t){g_text, sizeof g_text}, g_segment, CLAIMS_SEGMENT_MAX, &len),
                 CLAIMS_OK);
    CHECK_EQ_U64(t, len, CLAIMS_SEGMENT_MAX);
    CHECK_EQ_U64(t, g_segment[CLAIMS_SEGMENT_MAX - 1], 0x30);
    CHECK_EQ_U64(t, g_segment[CLAIMS_SEGMENT_MAX], CANARY);
    CHECK_EQ_I64(t, claims_decode((core_str_t){g_text, sizeof g_text}, g_segment, CLAIMS_SEGMENT_MAX - 1, &len),
                 CLAIMS_E_TOO_SMALL);
}

static void t_invalid_arguments_are_refused(ctest_t *t) {
    uint8_t out[ROOM];
    size_t len = SIZE_MAX;
    CHECK_EQ_I64(t, claims_decode(view_of("Zg"), out, sizeof out, NULL), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, claims_decode(view_of("Zg"), NULL, 1, &len), CLAIMS_E_ARG);
    CHECK_EQ_U64(t, len, 0);
    CHECK_EQ_I64(t, claims_decode((core_str_t){NULL, 2}, out, sizeof out, &len), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, claims_decode((core_str_t){NULL, 0}, NULL, 0, &len), CLAIMS_OK);
    CHECK_EQ_U64(t, len, 0);
}

CTEST_SUITE("claims_decode", {"rfc_4648_vectors_decode_without_padding", t_rfc_4648_vectors_decode_without_padding},
            {"dash_is_62_and_underscore_is_63", t_dash_is_62_and_underscore_is_63},
            {"bytes_outside_the_url_alphabet_are_refused", t_bytes_outside_the_url_alphabet_are_refused},
            {"length_one_more_than_a_multiple_of_four_is_refused",
             t_length_one_more_than_a_multiple_of_four_is_refused},
            {"non_zero_unused_bits_are_refused", t_non_zero_unused_bits_are_refused},
            {"cap_exactly_the_decoded_length_is_enough", t_cap_exactly_the_decoded_length_is_enough},
            {"cap_one_less_is_too_small", t_cap_one_less_is_too_small},
            {"bad_text_is_reported_before_too_small", t_bad_text_is_reported_before_too_small},
            {"a_segment_of_6144_bytes_fits_the_segment_limit", t_a_segment_of_6144_bytes_fits_the_segment_limit},
            {"invalid_arguments_are_refused", t_invalid_arguments_are_refused})
