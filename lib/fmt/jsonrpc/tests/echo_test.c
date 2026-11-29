#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/jsonrpc/jsonrpc.h"

static _Alignas(64) unsigned char g_req_mem[1u << 16];
static _Alignas(64) unsigned char g_back_mem[1u << 16];
static core_arena_t g_req;
static core_arena_t g_back;
static char g_out[4096];
static char g_full[4096];
static core_buf_t g_buf;
static json_writer_t g_w;

static core_str_t str(const char *c) { return core_str_from_cstr(c); }

static bool fresh_writer(size_t cap) {
    return core_buf_init(&g_buf, g_out, cap) && json_w_init(&g_w, &g_buf);
}

static const json_value_t *parse_back(ctest_t *t) {
    const json_value_t *root = NULL;
    CHECK(t, json_w_done(&g_w));
    CHECK(t, core_arena_init(&g_back, g_back_mem, sizeof g_back_mem));
    CHECK_EQ_I64(t, json_parse(&g_back, core_buf_str(&g_buf), NULL, &root, NULL), JSON_OK);
    return root;
}

static void check_same_id(ctest_t *t, const json_value_t *v, const jsonrpc_id_t *id) {
    core_str_t s = {NULL, 0};
    int64_t i = 0;
    if (id->kind == JSONRPC_ID_INT) {
        CHECK_EQ_I64(t, json_type(v), JSON_NUMBER);
        CHECK(t, json_get_i64(v, &i));
        CHECK_EQ_I64(t, i, id->i);
        return;
    }
    CHECK_EQ_I64(t, id->kind, JSONRPC_ID_STR);
    CHECK(t, json_get_str(v, &s));
    CHECK_EQ_U64(t, s.len, id->s.len);
    CHECK(t, s.len == 0 || memcmp(s.ptr, id->s.ptr, s.len) == 0);
}

static void echo_both_and_compare(ctest_t *t, const jsonrpc_id_t *id) {
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, id, JSONRPC_INVALID_REQUEST, str("Invalid Request"), NULL, 0);
    check_same_id(t, json_obj_get(parse_back(t), str("id")), id);
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_result_begin(&g_w, id);
    json_w_begin_object(&g_w);
    json_w_end_object(&g_w);
    jsonrpc_result_end(&g_w);
    check_same_id(t, json_obj_get(parse_back(t), str("id")), id);
}

static jsonrpc_rc_t parse_request(const char *body, jsonrpc_req_t *out) {
    if (!core_arena_init(&g_req, g_req_mem, sizeof g_req_mem)) {
        return (jsonrpc_rc_t)1;
    }
    return jsonrpc_parse(&g_req, str(body), out);
}

static void t_parsed_ids_echo_back_with_the_same_type_and_value(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":9223372036854775807}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":-9223372036854775808}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":-0}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":\"\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":\"7\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":\"a\\\"b\\\\c\\u0000\\u001f\\n\"}",
        "{\"jsonrpc\":\"2.0\",\"method\":\"m\",\"id\":\"\xc3\xa9\\u65e5\\ud83d\\ude00\"}",
    };
    for (size_t k = 0; k < sizeof bodies / sizeof bodies[0]; k++) {
        jsonrpc_req_t r;
        CHECK_EQ_I64(t, parse_request(bodies[k], &r), JSONRPC_OK);
        CHECK(t, r.id.kind != JSONRPC_ID_NONE);
        echo_both_and_compare(t, &r.id);
    }
}

static void t_invalid_request_id_echoes_into_its_error(ctest_t *t) {
    jsonrpc_req_t r;
    CHECK_EQ_I64(t, parse_request("{\"jsonrpc\":\"2.0\",\"id\":\"x\\ty\",\"method\":3}", &r), JSONRPC_INVALID_REQUEST);
    CHECK_EQ_I64(t, r.id.kind, JSONRPC_ID_STR);
    echo_both_and_compare(t, &r.id);
}

static size_t write_full_error(const jsonrpc_id_t *id, const core_str_t *sup, size_t n) {
    core_str_t s;
    if (!fresh_writer(sizeof g_out)) {
        return 0;
    }
    jsonrpc_error(&g_w, id, -32022, str("Unsupported \"version\""), sup, n);
    s = core_buf_str(&g_buf);
    memcpy(g_full, s.ptr, s.len);
    return json_w_done(&g_w) ? s.len : 0;
}

static void check_overflowed_prefix(ctest_t *t, size_t full_len) {
    core_str_t got = core_buf_str(&g_buf);
    const json_value_t *root = NULL;
    CHECK(t, !json_w_ok(&g_w));
    CHECK(t, core_buf_overflow(&g_buf));
    CHECK(t, got.len < full_len);
    CHECK(t, got.len == 0 || memcmp(got.ptr, g_full, got.len) == 0);
    CHECK(t, core_arena_init(&g_back, g_back_mem, sizeof g_back_mem));
    CHECK(t, json_parse(&g_back, got, NULL, &root, NULL) != JSON_OK);
}

static void t_overflow_leaves_an_invalid_prefix_and_a_failed_writer(ctest_t *t) {
    const core_str_t sup[] = {str("2026-07-28"), str("2025-11-25")};
    jsonrpc_id_t id = {JSONRPC_ID_STR, 0, {"id\"\xc3\xa9", 5}};
    size_t full = write_full_error(&id, sup, 2);
    CHECK(t, full > 0);
    for (size_t cap = 0; cap <= full; cap++) {
        CHECK(t, fresh_writer(cap));
        jsonrpc_error(&g_w, &id, -32022, str("Unsupported \"version\""), sup, 2);
        check_overflowed_prefix(t, full);
    }
    CHECK(t, fresh_writer(full + 1u));
    jsonrpc_error(&g_w, &id, -32022, str("Unsupported \"version\""), sup, 2);
    CHECK(t, json_w_done(&g_w));
    CHECK_EQ_U64(t, core_buf_len(&g_buf), full);
}

static void t_after_overflow_a_reinitialised_buffer_takes_a_short_error(ctest_t *t) {
    jsonrpc_id_t id = {JSONRPC_ID_INT, 3, {NULL, 0}};
    const json_value_t *root;
    int64_t code = 0;
    CHECK(t, fresh_writer(20));
    jsonrpc_result_begin(&g_w, &id);
    json_w_string(&g_w, str("a result that does not fit in twenty bytes"));
    jsonrpc_result_end(&g_w);
    CHECK(t, !json_w_ok(&g_w));
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -32603, str("Internal error"), NULL, 0);
    root = parse_back(t);
    CHECK(t, json_get_i64(json_obj_get(json_obj_get(root, str("error")), str("code")), &code));
    CHECK_EQ_I64(t, code, -32603);
}

CTEST_SUITE("jsonrpc_echo",
            {"parsed_ids_echo_back_with_the_same_type_and_value", t_parsed_ids_echo_back_with_the_same_type_and_value},
            {"invalid_request_id_echoes_into_its_error", t_invalid_request_id_echoes_into_its_error},
            {"overflow_leaves_an_invalid_prefix_and_a_failed_writer",
             t_overflow_leaves_an_invalid_prefix_and_a_failed_writer},
            {"after_overflow_a_reinitialised_buffer_takes_a_short_error",
             t_after_overflow_a_reinitialised_buffer_takes_a_short_error})
