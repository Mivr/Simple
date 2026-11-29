#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jsonrpc/jsonrpc.h"

enum { MiB = 1024 * 1024, BIG_ARENA = 4 * MiB, BODY_CAP = 8 * MiB + 2 };

static _Alignas(64) unsigned char g_mem[BIG_ARENA];
static char g_body[BODY_CAP];
static core_arena_t g_a;
static core_buf_t g_b;

static core_str_t str(const char *c) { return core_str_from_cstr(c); }

static void body_start(const char *head) {
    if (core_buf_init(&g_b, g_body, sizeof g_body)) {
        core_buf_put_str(&g_b, str(head));
    }
}

static void body_repeat(char c, size_t n) {
    for (size_t k = 0; k < n; k++) {
        core_buf_put_char(&g_b, c);
    }
}

static core_str_t body_end(const char *tail) {
    core_buf_put_str(&g_b, str(tail));
    return core_buf_overflow(&g_b) ? (core_str_t){NULL, 0} : core_buf_str(&g_b);
}

static jsonrpc_rc_t parse_in(size_t arena_cap, core_str_t body, jsonrpc_req_t *out) {
    if (!core_arena_init(&g_a, g_mem, arena_cap)) {
        return (jsonrpc_rc_t)1;
    }
    return jsonrpc_parse(&g_a, body, out);
}

static core_str_t params_nested(size_t depth) {
    body_start("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"m\",\"params\":");
    body_repeat('[', depth);
    body_repeat(']', depth);
    return body_end("}");
}

static void t_params_nested_63_deep_is_ok_and_64_is_parse_error(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, params_nested(63), &r), JSONRPC_OK);
    CHECK_EQ_I64(t, json_type(r.params), JSON_ARRAY);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, params_nested(64), &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, params_nested(1000), &r), JSONRPC_PARSE_ERROR);
}

static void t_too_deep_wins_over_an_invalid_shape(ctest_t *t) {
    jsonrpc_req_t r;
    body_start("{\"jsonrpc\":\"1.0\",\"id\":null,\"params\":");
    body_repeat('[', 64);
    body_repeat(']', 64);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, body_end("}"), &r), JSONRPC_PARSE_ERROR);
    body_start("");
    body_repeat('[', 65);
    body_repeat(']', 65);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, body_end(""), &r), JSONRPC_PARSE_ERROR);
}

static core_str_t padded_request(size_t total) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"method\":\"m\"}";
    body_start(head);
    body_repeat(' ', total - (sizeof head - 1u));
    return body_end("");
}

static void t_body_of_8_mib_is_ok_and_one_byte_more_is_parse_error(ctest_t *t) {
    jsonrpc_req_t r;
    core_str_t at_limit = padded_request(8u * MiB);
    CHECK_EQ_U64(t, at_limit.len, 8u * MiB);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, at_limit, &r), JSONRPC_OK);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, padded_request(8u * MiB + 1u), &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
}

static core_str_t method_of_length(size_t n) {
    body_start("{\"jsonrpc\":\"2.0\",\"method\":\"");
    body_repeat('a', n);
    return body_end("\"}");
}

static void t_method_of_1_mib_is_ok_and_one_byte_more_is_parse_error(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, method_of_length(MiB), &r), JSONRPC_OK);
    CHECK_EQ_U64(t, r.method.len, MiB);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, method_of_length(MiB + 1u), &r), JSONRPC_PARSE_ERROR);
}

static core_str_t params_of_n_numbers(size_t n) {
    body_start("{\"jsonrpc\":\"2.0\",\"id\":\"big\",\"method\":\"m\",\"params\":[0");
    for (size_t k = 1; k < n; k++) {
        core_buf_put_str(&g_b, str(",7"));
    }
    return body_end("]}");
}

static void t_oversized_params_in_a_small_arena_is_parse_error(ctest_t *t) {
    jsonrpc_req_t r;
    core_str_t body = params_of_n_numbers(5000);
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, body, &r), JSONRPC_OK);
    CHECK_EQ_U64(t, json_len(r.params), 5000);
    CHECK_EQ_I64(t, parse_in(4096, body, &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_NONE);
    CHECK_EQ_I64(t, parse_in(0, body, &r), JSONRPC_PARSE_ERROR);
}

static size_t smallest_arena_that_parses(core_str_t body, size_t limit) {
    jsonrpc_req_t r;
    for (size_t cap = 0; cap <= limit; cap++) {
        if (parse_in(cap, body, &r) == JSONRPC_OK) {
            return cap;
        }
    }
    return SIZE_MAX;
}

static void t_every_arena_below_the_need_is_parse_error_and_above_is_ok(ctest_t *t) {
    jsonrpc_req_t r;
    core_str_t body = str("{\"jsonrpc\":\"2.0\",\"id\":\"q\\\"7\",\"method\":\"tools/call\",\"params\":{\"a\":[1,{}]}}");
    size_t need = smallest_arena_that_parses(body, 1u << 15);
    CHECK(t, need > 0 && need < (1u << 15));
    for (size_t cap = 0; cap < need; cap++) {
        CHECK_EQ_I64(t, parse_in(cap, body, &r), JSONRPC_PARSE_ERROR);
        CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
    }
    for (size_t cap = need; cap < need + 256u; cap++) {
        CHECK_EQ_I64(t, parse_in(cap, body, &r), JSONRPC_OK);
        CHECK(t, core_str_eq(r.id.s, str("q\"7")));
    }
}

static void t_arena_too_small_wins_over_an_invalid_shape(ctest_t *t) {
    jsonrpc_req_t r;
    core_str_t body = str("{\"jsonrpc\":\"1.0\",\"id\":[1,2,3],\"method\":5,\"params\":7}");
    size_t dom;
    CHECK_EQ_I64(t, parse_in(BIG_ARENA, body, &r), JSONRPC_INVALID_REQUEST);
    dom = core_arena_used(&g_a);
    CHECK(t, dom > 0);
    for (size_t cap = 0; cap < dom; cap++) {
        CHECK_EQ_I64(t, parse_in(cap, body, &r), JSONRPC_PARSE_ERROR);
    }
}

CTEST_SUITE("jsonrpc_limits",
            {"params_nested_63_deep_is_ok_and_64_is_parse_error", t_params_nested_63_deep_is_ok_and_64_is_parse_error},
            {"too_deep_wins_over_an_invalid_shape", t_too_deep_wins_over_an_invalid_shape},
            {"body_of_8_mib_is_ok_and_one_byte_more_is_parse_error",
             t_body_of_8_mib_is_ok_and_one_byte_more_is_parse_error},
            {"method_of_1_mib_is_ok_and_one_byte_more_is_parse_error",
             t_method_of_1_mib_is_ok_and_one_byte_more_is_parse_error},
            {"oversized_params_in_a_small_arena_is_parse_error", t_oversized_params_in_a_small_arena_is_parse_error},
            {"every_arena_below_the_need_is_parse_error_and_above_is_ok",
             t_every_arena_below_the_need_is_parse_error_and_above_is_ok},
            {"arena_too_small_wins_over_an_invalid_shape", t_arena_too_small_wins_over_an_invalid_shape})
