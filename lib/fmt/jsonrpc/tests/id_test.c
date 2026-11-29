#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jsonrpc/jsonrpc.h"

static _Alignas(64) unsigned char g_mem[1u << 16];
static core_arena_t g_a;
static char g_body[512];

static core_str_t str(const char *c) { return core_str_from_cstr(c); }

static core_str_t request_with_id(const char *id_text, size_t n) {
    core_buf_t b;
    if (!core_buf_init(&b, g_body, sizeof g_body)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&b, str("{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":"));
    core_buf_put(&b, id_text, n);
    core_buf_put_char(&b, '}');
    return core_buf_overflow(&b) ? (core_str_t){NULL, 0} : core_buf_str(&b);
}

static jsonrpc_rc_t parse_id(const char *id_text, jsonrpc_req_t *out) {
    if (!core_arena_init(&g_a, g_mem, sizeof g_mem)) {
        return (jsonrpc_rc_t)1;
    }
    return jsonrpc_parse(&g_a, request_with_id(id_text, strlen(id_text)), out);
}

static void expect_int_id(ctest_t *t, const char *id_text, int64_t want) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_id(id_text, &r), JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_INT);
    CHECK_EQ_I64(t, r.id.i, want);
}

static void expect_str_id(ctest_t *t, const char *id_text, const char *want, size_t want_len) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_id(id_text, &r), JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_STR);
    CHECK_EQ_MEM(t, r.id.s.ptr, r.id.s.len, want, want_len);
}

static void expect_invalid_id(ctest_t *t, const char *id_text) {
    jsonrpc_req_t r;
    jsonrpc_rc_t rc = parse_id(id_text, &r);
    if (rc != JSONRPC_INVALID_REQUEST) {
        CHECK_EQ_STR(t, id_text, "the id of the failing case");
    }
    CHECK_EQ_I64(t, rc, JSONRPC_INVALID_REQUEST);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_NONE);
}

static void t_int_ids_at_the_int64_boundaries_are_exact(ctest_t *t) {
    expect_int_id(t, "9223372036854775807", INT64_MAX);
    expect_int_id(t, "9223372036854775806", INT64_MAX - 1);
    expect_int_id(t, "-9223372036854775808", INT64_MIN);
    expect_int_id(t, "-9223372036854775807", INT64_MIN + 1);
    expect_int_id(t, "0", 0);
    expect_int_id(t, "-0", 0);
    expect_int_id(t, "-1", -1);
    expect_int_id(t, "4294967296", 4294967296LL);
}

static void t_int_ids_beyond_int64_are_invalid_request(ctest_t *t) {
    expect_invalid_id(t, "9223372036854775808");
    expect_invalid_id(t, "-9223372036854775809");
    expect_invalid_id(t, "18446744073709551616");
    expect_invalid_id(t, "123456789012345678901234567890123456789012345678901234567890");
    expect_invalid_id(t, "-99999999999999999999");
}

static void t_fraction_or_exponent_ids_are_invalid_request(ctest_t *t) {
    expect_invalid_id(t, "1.5");
    expect_invalid_id(t, "1.0");
    expect_invalid_id(t, "0.0");
    expect_invalid_id(t, "-0.5");
    expect_invalid_id(t, "1e2");
    expect_invalid_id(t, "1E+2");
    expect_invalid_id(t, "1e-2");
    expect_invalid_id(t, "1e400");
    expect_invalid_id(t, "9223372036854775807.0");
}

static void t_empty_string_id_is_a_string_of_length_zero(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_id("\"\"", &r), JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_STR);
    CHECK_EQ_U64(t, r.id.s.len, 0);
}

static void t_string_ids_are_decoded(ctest_t *t) {
    expect_str_id(t, "\"abc\"", "abc", 3);
    expect_str_id(t, "\"1\"", "1", 1);
    expect_str_id(t, "\"a\\\"b\\\\c\\/d\"", "a\"b\\c/d", 7);
    expect_str_id(t, "\"\\n\\t\\r\\b\\f\"", "\n\t\r\b\f", 5);
    expect_str_id(t, "\"x\\u0000y\\u001f\"", "x\0y\x1f", 4);
    expect_str_id(t, "\"\\u00e9\\u65e5\"", "\xc3\xa9\xe6\x97\xa5", 5);
    expect_str_id(t, "\"\\ud83d\\ude00\"", "\xf0\x9f\x98\x80", 4);
}

static void t_non_ascii_string_ids_are_kept_verbatim(ctest_t *t) {
    expect_str_id(t, "\"\xc3\xa9t\xc3\xa9\"", "\xc3\xa9t\xc3\xa9", 5);
    expect_str_id(t, "\"\xe6\x97\xa5\xe6\x9c\xac\"", "\xe6\x97\xa5\xe6\x9c\xac", 6);
    expect_str_id(t, "\"\xf0\x9f\x98\x80\"", "\xf0\x9f\x98\x80", 4);
    expect_str_id(t, "\"\x7f\"", "\x7f", 1);
}

static void t_invalid_utf8_string_id_is_parse_error(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_id("\"\xc0\xaf\"", &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_I64(t, parse_id("\"\xed\xa0\x80\"", &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_I64(t, parse_id("\"\\udc00\"", &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_NONE);
}

CTEST_SUITE("jsonrpc_id", {"int_ids_at_the_int64_boundaries_are_exact", t_int_ids_at_the_int64_boundaries_are_exact},
            {"int_ids_beyond_int64_are_invalid_request", t_int_ids_beyond_int64_are_invalid_request},
            {"fraction_or_exponent_ids_are_invalid_request", t_fraction_or_exponent_ids_are_invalid_request},
            {"empty_string_id_is_a_string_of_length_zero", t_empty_string_id_is_a_string_of_length_zero},
            {"string_ids_are_decoded", t_string_ids_are_decoded},
            {"non_ascii_string_ids_are_kept_verbatim", t_non_ascii_string_ids_are_kept_verbatim},
            {"invalid_utf8_string_id_is_parse_error", t_invalid_utf8_string_id_is_parse_error})
