#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"

static char g_long[CLAIMS_TOKEN_MAX + 1];

static core_str_t view_of(const char *text) { return core_str_from_cstr(text); }

static claims_rc_t split(const char *token) {
    claims_parts_t parts;
    return claims_split(view_of(token), &parts);
}

static core_str_t long_token(size_t len) {
    memset(g_long, 'A', len);
    g_long[1] = '.';
    g_long[3] = '.';
    return (core_str_t){g_long, len};
}

static void expect_view(ctest_t *t, core_str_t view, const char *start, const char *want) {
    CHECK(t, view.ptr == start);
    CHECK_EQ_MEM(t, view.ptr, view.len, want, strlen(want));
}

static void t_three_segments_are_viewed_in_place(ctest_t *t) {
    const char *token = "eyJh.eyJi.c2ln";
    claims_parts_t parts;
    CHECK_EQ_I64(t, claims_split(view_of(token), &parts), CLAIMS_OK);
    expect_view(t, parts.header, token, "eyJh");
    expect_view(t, parts.payload, token + 5, "eyJi");
    expect_view(t, parts.signature, token + 10, "c2ln");
    expect_view(t, parts.signed_part, token, "eyJh.eyJi");
}

static void t_dots_other_than_two_are_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, split("eyJh"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.eyJi"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.eyJi.c2ln.c2ln"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.eyJi.c2ln."), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split(""), CLAIMS_E_SHAPE);
}

static void t_empty_header_or_payload_is_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, split(".eyJi.c2ln"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh..c2ln"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split(".."), CLAIMS_E_SHAPE);
}

static void t_empty_signature_is_accepted(ctest_t *t) {
    const char *token = "eyJh.eyJi.";
    claims_parts_t parts;
    CHECK_EQ_I64(t, claims_split(view_of(token), &parts), CLAIMS_OK);
    CHECK_EQ_U64(t, parts.signature.len, 0);
    expect_view(t, parts.signed_part, token, "eyJh.eyJi");
}

static void t_bytes_outside_the_url_alphabet_are_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, split("eyJh.eyJi.c2ln="), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh=.eyJi.c2ln"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.ey Ji.c2ln"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.eyJi.c2+n"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.ey/i.c2ln"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("eyJh.eyJi.c2\xc3\xa9"), CLAIMS_E_SHAPE);
    CHECK_EQ_I64(t, split("-_09.azAZ.-_"), CLAIMS_OK);
}

static void t_token_of_8192_bytes_is_split_and_8193_is_too_long(ctest_t *t) {
    claims_parts_t parts;
    CHECK_EQ_I64(t, claims_split(long_token(CLAIMS_TOKEN_MAX), &parts), CLAIMS_OK);
    CHECK_EQ_U64(t, parts.signature.len, CLAIMS_TOKEN_MAX - 4);
    CHECK_EQ_U64(t, parts.signed_part.len, 3);
    CHECK_EQ_I64(t, claims_split(long_token(CLAIMS_TOKEN_MAX + 1), &parts), CLAIMS_E_TOO_LONG);
}

static void t_too_long_is_reported_before_the_shape(ctest_t *t) {
    claims_parts_t parts;
    memset(g_long, '=', sizeof g_long);
    CHECK_EQ_I64(t, claims_split((core_str_t){g_long, sizeof g_long}, &parts), CLAIMS_E_TOO_LONG);
}

static void t_null_arguments_are_refused(ctest_t *t) {
    claims_parts_t parts;
    core_str_t absent = {NULL, 0};
    CHECK_EQ_I64(t, claims_split(view_of("eyJh.eyJi.c2ln"), NULL), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, claims_split((core_str_t){NULL, 3}, &parts), CLAIMS_E_ARG);
    CHECK_EQ_I64(t, claims_split(absent, &parts), CLAIMS_E_SHAPE);
}

static void t_parts_are_untouched_on_failure(ctest_t *t) {
    claims_parts_t parts = {view_of("h"), view_of("p"), view_of("s"), view_of("x")};
    CHECK_EQ_I64(t, claims_split(view_of("eyJh.eyJi.c2=n"), &parts), CLAIMS_E_SHAPE);
    CHECK_EQ_MEM(t, parts.header.ptr, parts.header.len, "h", 1);
    CHECK_EQ_MEM(t, parts.signed_part.ptr, parts.signed_part.len, "x", 1);
}

CTEST_SUITE("claims_split", {"three_segments_are_viewed_in_place", t_three_segments_are_viewed_in_place},
            {"dots_other_than_two_are_a_shape_error", t_dots_other_than_two_are_a_shape_error},
            {"empty_header_or_payload_is_a_shape_error", t_empty_header_or_payload_is_a_shape_error},
            {"empty_signature_is_accepted", t_empty_signature_is_accepted},
            {"bytes_outside_the_url_alphabet_are_a_shape_error", t_bytes_outside_the_url_alphabet_are_a_shape_error},
            {"token_of_8192_bytes_is_split_and_8193_is_too_long",
             t_token_of_8192_bytes_is_split_and_8193_is_too_long},
            {"too_long_is_reported_before_the_shape", t_too_long_is_reported_before_the_shape},
            {"null_arguments_are_refused", t_null_arguments_are_refused},
            {"parts_are_untouched_on_failure", t_parts_are_untouched_on_failure})
