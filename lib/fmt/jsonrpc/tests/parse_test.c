#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jsonrpc/jsonrpc.h"

static _Alignas(64) unsigned char g_mem[1u << 16];
static core_arena_t g_a;
static int g_sentinel;

static core_str_t str(const char *c) { return core_str_from_cstr(c); }

static core_str_t bytes(const char *p, size_t n) { return (core_str_t){p, n}; }

static const json_value_t *sentinel(void) { return (const json_value_t *)(const void *)&g_sentinel; }

static void preset_garbage(jsonrpc_req_t *out) {
    out->id.kind = JSONRPC_ID_STR;
    out->id.i = 77;
    out->id.s = str("garbage");
    out->method = str("garbage");
    out->params = sentinel();
}

static jsonrpc_rc_t run(core_str_t body, jsonrpc_req_t *out) {
    preset_garbage(out);
    if (!core_arena_init(&g_a, g_mem, sizeof g_mem)) {
        return (jsonrpc_rc_t)1;
    }
    return jsonrpc_parse(&g_a, body, out);
}

static jsonrpc_rc_t run_c(const char *body, jsonrpc_req_t *out) { return run(str(body), out); }

static bool is_empty_req(const jsonrpc_req_t *r) {
    return r->id.kind == JSONRPC_ID_NONE && r->id.i == 0 && r->id.s.len == 0 && r->method.ptr == NULL &&
           r->method.len == 0 && r->params == NULL;
}

static bool has_no_method_or_params(const jsonrpc_req_t *r) {
    return r->method.ptr == NULL && r->method.len == 0 && r->params == NULL;
}

static void expect_each(ctest_t *t, const char *const *bodies, size_t n, jsonrpc_rc_t want) {
    for (size_t k = 0; k < n; k++) {
        jsonrpc_req_t r;
        jsonrpc_rc_t rc = run_c(bodies[k], &r);
        if (rc != want) {
            CHECK_EQ_STR(t, bodies[k], "the body of the failing case");
        }
        CHECK_EQ_I64(t, rc, want);
        CHECK(t, has_no_method_or_params(&r));
        if (want == JSONRPC_PARSE_ERROR) {
            CHECK(t, is_empty_req(&r));
            CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
        }
    }
}

static void t_request_with_int_id_and_object_params_is_ok(ctest_t *t) {
    jsonrpc_req_t r;
    int64_t v = 0;
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\",\"params\":{\"a\":5}}", &r),
                 JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_INT);
    CHECK_EQ_I64(t, r.id.i, 7);
    CHECK(t, core_str_eq(r.method, str("tools/list")));
    CHECK_EQ_I64(t, json_type(r.params), JSON_OBJECT);
    CHECK_EQ_U64(t, json_len(r.params), 1);
    CHECK(t, json_get_i64(json_obj_get(r.params, str("a")), &v) && v == 5);
}

static void t_request_with_str_id_array_params_any_order_is_ok(ctest_t *t) {
    jsonrpc_req_t r;
    core_str_t s;
    CHECK_EQ_I64(t, run_c(" \r\n{\"method\":\"sum\",\"params\":[1,\"x\"],\"id\":\"req-1\",\"jsonrpc\":\"2.0\"}\t", &r),
                 JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_STR);
    CHECK(t, core_str_eq(r.id.s, str("req-1")));
    CHECK(t, core_str_eq(r.method, str("sum")));
    CHECK_EQ_I64(t, json_type(r.params), JSON_ARRAY);
    CHECK_EQ_U64(t, json_len(r.params), 2);
    CHECK(t, json_get_str(json_at(r.params, 1), &s) && core_str_eq(s, str("x")));
}

static void t_notification_has_id_kind_none(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}", &r), JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_NONE);
    CHECK(t, core_str_eq(r.method, str("notifications/initialized")));
    CHECK(t, r.params == NULL);
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"method\":\"n\",\"params\":[]}", &r), JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_NONE);
    CHECK_EQ_I64(t, json_type(r.params), JSON_ARRAY);
    CHECK_EQ_U64(t, json_len(r.params), 0);
    CHECK(t, core_arena_used(&g_a) > 0);
}

static void t_params_absent_is_null_and_object_or_array_is_kept(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}", &r), JSONRPC_OK);
    CHECK(t, r.params == NULL);
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\",\"params\":{}}", &r), JSONRPC_OK);
    CHECK_EQ_I64(t, json_type(r.params), JSON_OBJECT);
    CHECK_EQ_U64(t, json_len(r.params), 0);
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\",\"params\":[[{}]]}", &r), JSONRPC_OK);
    CHECK_EQ_I64(t, json_type(r.params), JSON_ARRAY);
    CHECK_EQ_I64(t, json_type(json_at(json_at(r.params, 0), 0)), JSON_OBJECT);
}

static void t_unknown_members_are_ignored(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t,
                 run_c("{\"x\":null,\"jsonrpc\":\"2.0\",\"result\":{\"a\":[1]},\"error\":3,\"id\":2,"
                       "\"method\":\"m\",\"ID\":\"other\",\"Method\":5,\"params\":{},\"zzz\":[true]}",
                       &r),
                 JSONRPC_OK);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_INT);
    CHECK_EQ_I64(t, r.id.i, 2);
    CHECK(t, core_str_eq(r.method, str("m")));
    CHECK_EQ_I64(t, json_type(r.params), JSON_OBJECT);
}

static void t_members_are_compared_decoded(ctest_t *t) {
    static const char nul_method[] = "{\"jsonrpc\":\"2.0\",\"method\":\"a\\u0000b\"}";
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, run_c("{\"json\\u0072pc\":\"2\\u002e0\",\"\\u006dethod\":\"a\\/b\\u00e9\",\"i\\u0064\":3}", &r),
                 JSONRPC_OK);
    CHECK(t, core_str_eq(r.method, str("a/b\xc3\xa9")));
    CHECK_EQ_I64(t, r.id.i, 3);
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"method\":\"\",\"id\":3}", &r), JSONRPC_OK);
    CHECK_EQ_U64(t, r.method.len, 0);
    CHECK_EQ_I64(t, run(bytes(nul_method, sizeof nul_method - 1u), &r), JSONRPC_OK);
    CHECK(t, core_str_eq(r.method, bytes("a\0b", 3)));
}

static void t_not_json_is_parse_error(ctest_t *t) {
    static const char *const bodies[] = {
        "",
        "   ",
        "{",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\"} {}",
        "{'jsonrpc':'2.0','method':'m'}",
        "\xef\xbb\xbf{\"jsonrpc\":\"2.0\",\"method\":\"m\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"\xc3\x28\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":01}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":\"\\ud800\"}",
        "nul",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_PARSE_ERROR);
}

static void t_duplicate_keys_are_parse_error(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"jsonrpc\":\"2.0\",\"method\":\"m\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1,\"id\":2}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"method\":\"n\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"params\":{\"a\":1,\"\\u0061\":2}}",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_PARSE_ERROR);
}

static void t_batch_or_non_object_root_is_invalid_request(ctest_t *t) {
    static const char *const bodies[] = {
        "[]",
        "[{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"m\"}]",
        "[{\"jsonrpc\":\"2.0\",\"method\":\"a\"},{\"jsonrpc\":\"2.0\",\"method\":\"b\"}]",
        "1",
        "\"{}\"",
        "null",
        "true",
        "{}",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_INVALID_REQUEST);
}

static void t_version_other_than_string_2_0_is_invalid_request(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":\"1.0\",\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":2.0,\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":\"2.0 \",\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":\"2\",\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":\"2.00\",\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":null,\"method\":\"m\",\"id\":1}",
        "{\"jsonrpc\":[\"2.0\"],\"method\":\"m\",\"id\":1}",
        "{\"JSONRPC\":\"2.0\",\"method\":\"m\",\"id\":1}",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_INVALID_REQUEST);
}

static void t_method_missing_or_not_string_is_invalid_request(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"id\":1}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":1}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":null}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":[\"m\"]}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":{\"m\":1}}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":true}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{}}",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_INVALID_REQUEST);
}

static void t_id_neither_integer_nor_string_is_invalid_request(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":null}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1.5}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1.0}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1e2}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":{}}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":{\"i\":1}}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":[]}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":[1]}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":true}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":false}",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_INVALID_REQUEST);
}

static void t_scalar_params_is_invalid_request(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1,\"params\":1}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1,\"params\":\"{}\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1,\"params\":null}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":1,\"params\":true}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"params\":-2.5}",
    };
    expect_each(t, bodies, sizeof bodies / sizeof bodies[0], JSONRPC_INVALID_REQUEST);
}

static void t_invalid_request_keeps_a_valid_id_for_the_echo(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"1.0\",\"method\":\"m\",\"id\":\"k\\\"1\"}", &r), JSONRPC_INVALID_REQUEST);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_STR);
    CHECK(t, core_str_eq(r.id.s, str("k\"1")));
    CHECK(t, core_arena_used(&g_a) > 0);
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"id\":-4,\"params\":3,\"method\":\"m\"}", &r),
                 JSONRPC_INVALID_REQUEST);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_INT);
    CHECK_EQ_I64(t, r.id.i, -4);
    CHECK(t, has_no_method_or_params(&r));
}

static void t_invalid_request_without_a_valid_id_has_id_none(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\",\"id\":1.5,\"method\":\"m\"}", &r), JSONRPC_INVALID_REQUEST);
    CHECK(t, is_empty_req(&r));
    CHECK_EQ_I64(t, run_c("[{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"m\"}]", &r), JSONRPC_INVALID_REQUEST);
    CHECK(t, is_empty_req(&r));
    CHECK_EQ_I64(t, run_c("{\"jsonrpc\":\"2.0\"}", &r), JSONRPC_INVALID_REQUEST);
    CHECK(t, is_empty_req(&r));
}

static void t_null_arguments_are_parse_error(ctest_t *t) {
    jsonrpc_req_t r;
    core_str_t body = str("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"m\"}");
    CHECK(t, core_arena_init(&g_a, g_mem, sizeof g_mem));
    CHECK_EQ_I64(t, jsonrpc_parse(&g_a, body, NULL), JSONRPC_PARSE_ERROR);
    CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
    preset_garbage(&r);
    CHECK_EQ_I64(t, jsonrpc_parse(NULL, body, &r), JSONRPC_PARSE_ERROR);
    CHECK(t, is_empty_req(&r));
    preset_garbage(&r);
    CHECK_EQ_I64(t, jsonrpc_parse(&g_a, bytes(NULL, 5), &r), JSONRPC_PARSE_ERROR);
    CHECK(t, is_empty_req(&r));
    CHECK_EQ_I64(t, jsonrpc_parse(&g_a, bytes(NULL, 0), &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_U64(t, core_arena_used(&g_a), 0);
}

static void t_parse_error_rewinds_and_ok_appends_to_the_arena(ctest_t *t) {
    jsonrpc_req_t r;
    size_t m;
    const char *lo;
    CHECK(t, core_arena_init(&g_a, g_mem, sizeof g_mem));
    CHECK(t, core_arena_alloc(&g_a, 3, 1) != NULL);
    m = core_arena_mark(&g_a);
    lo = (const char *)g_mem + m;
    CHECK_EQ_I64(t, jsonrpc_parse(&g_a, str("{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":"), &r), JSONRPC_PARSE_ERROR);
    CHECK_EQ_U64(t, core_arena_used(&g_a), m);
    CHECK_EQ_I64(t, jsonrpc_parse(&g_a, str("{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":\"abc\"}"), &r), JSONRPC_OK);
    CHECK(t, core_arena_used(&g_a) > m);
    CHECK(t, r.id.s.ptr >= lo && r.id.s.ptr + r.id.s.len <= (const char *)g_mem + core_arena_used(&g_a));
    CHECK(t, core_arena_reset_to(&g_a, m));
}

CTEST_SUITE("jsonrpc_parse",
            {"request_with_int_id_and_object_params_is_ok", t_request_with_int_id_and_object_params_is_ok},
            {"request_with_str_id_array_params_any_order_is_ok", t_request_with_str_id_array_params_any_order_is_ok},
            {"notification_has_id_kind_none", t_notification_has_id_kind_none},
            {"params_absent_is_null_and_object_or_array_is_kept",
             t_params_absent_is_null_and_object_or_array_is_kept},
            {"unknown_members_are_ignored", t_unknown_members_are_ignored},
            {"members_are_compared_decoded", t_members_are_compared_decoded},
            {"not_json_is_parse_error", t_not_json_is_parse_error},
            {"duplicate_keys_are_parse_error", t_duplicate_keys_are_parse_error},
            {"batch_or_non_object_root_is_invalid_request", t_batch_or_non_object_root_is_invalid_request},
            {"version_other_than_string_2_0_is_invalid_request", t_version_other_than_string_2_0_is_invalid_request},
            {"method_missing_or_not_string_is_invalid_request", t_method_missing_or_not_string_is_invalid_request},
            {"id_neither_integer_nor_string_is_invalid_request", t_id_neither_integer_nor_string_is_invalid_request},
            {"scalar_params_is_invalid_request", t_scalar_params_is_invalid_request},
            {"invalid_request_keeps_a_valid_id_for_the_echo", t_invalid_request_keeps_a_valid_id_for_the_echo},
            {"invalid_request_without_a_valid_id_has_id_none", t_invalid_request_without_a_valid_id_has_id_none},
            {"null_arguments_are_parse_error", t_null_arguments_are_parse_error},
            {"parse_error_rewinds_and_ok_appends_to_the_arena", t_parse_error_rewinds_and_ok_appends_to_the_arena})
