#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/jsonrpc/jsonrpc.h"

static _Alignas(64) unsigned char g_back_mem[1u << 16];
static core_arena_t g_back;
static char g_out[4096];
static core_buf_t g_buf;
static json_writer_t g_w;

static core_str_t str(const char *c) { return core_str_from_cstr(c); }

static core_str_t bytes(const char *p, size_t n) { return (core_str_t){p, n}; }

static jsonrpc_id_t int_id(int64_t i) { return (jsonrpc_id_t){JSONRPC_ID_INT, i, {NULL, 0}}; }

static jsonrpc_id_t str_id(core_str_t s) { return (jsonrpc_id_t){JSONRPC_ID_STR, 0, s}; }

static jsonrpc_id_t kind_id(jsonrpc_id_kind_t k) { return (jsonrpc_id_t){k, 5, {"s", 1}}; }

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

static void check_str_value(ctest_t *t, const json_value_t *v, core_str_t want) {
    core_str_t s = {NULL, 0};
    CHECK_EQ_I64(t, json_type(v), JSON_STRING);
    CHECK(t, json_get_str(v, &s));
    CHECK_EQ_MEM(t, s.ptr, s.len, want.ptr, want.len);
}

static void check_id_value(ctest_t *t, const json_value_t *v, const jsonrpc_id_t *id) {
    int64_t i = 0;
    if (id != NULL && id->kind == JSONRPC_ID_INT) {
        CHECK_EQ_I64(t, json_type(v), JSON_NUMBER);
        CHECK(t, json_get_i64(v, &i));
        CHECK_EQ_I64(t, i, id->i);
    } else if (id != NULL && id->kind == JSONRPC_ID_STR) {
        check_str_value(t, v, id->s);
    } else {
        CHECK_EQ_I64(t, json_type(v), JSON_NULL);
    }
}

static void check_envelope(ctest_t *t, const json_value_t *root, const jsonrpc_id_t *id, const char *last) {
    CHECK_EQ_I64(t, json_type(root), JSON_OBJECT);
    CHECK_EQ_U64(t, json_len(root), 3);
    CHECK(t, core_str_eq(json_key_at(root, 0), str("jsonrpc")));
    CHECK(t, core_str_eq(json_key_at(root, 1), str("id")));
    CHECK(t, core_str_eq(json_key_at(root, 2), str(last)));
    check_str_value(t, json_at(root, 0), str("2.0"));
    check_id_value(t, json_at(root, 1), id);
}

static const json_value_t *check_error(ctest_t *t, const jsonrpc_id_t *id, int32_t code, core_str_t msg) {
    const json_value_t *root = parse_back(t);
    const json_value_t *err = json_obj_get(root, str("error"));
    int64_t c = 0;
    check_envelope(t, root, id, "error");
    CHECK_EQ_I64(t, json_type(err), JSON_OBJECT);
    CHECK(t, core_str_eq(json_key_at(err, 0), str("code")));
    CHECK(t, core_str_eq(json_key_at(err, 1), str("message")));
    CHECK(t, json_get_i64(json_obj_get(err, str("code")), &c));
    CHECK_EQ_I64(t, c, code);
    check_str_value(t, json_obj_get(err, str("message")), msg);
    return err;
}

static void echo_error_and_check(ctest_t *t, const jsonrpc_id_t *id) {
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, id, JSONRPC_INVALID_REQUEST, str("Invalid Request"), NULL, 0);
    (void)check_error(t, id, JSONRPC_INVALID_REQUEST, str("Invalid Request"));
}

static void echo_result_and_check(ctest_t *t, const jsonrpc_id_t *id) {
    const json_value_t *root;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_result_begin(&g_w, id);
    json_w_i64(&g_w, 42);
    jsonrpc_result_end(&g_w);
    root = parse_back(t);
    check_envelope(t, root, id, "result");
}

static void t_int_ids_at_the_int64_boundaries_echo_as_numbers(ctest_t *t) {
    static const int64_t ids[] = {0, 1, -1, INT64_MAX, INT64_MIN, INT64_MAX - 1, INT64_MIN + 1};
    for (size_t k = 0; k < sizeof ids / sizeof ids[0]; k++) {
        jsonrpc_id_t id = int_id(ids[k]);
        echo_error_and_check(t, &id);
        echo_result_and_check(t, &id);
    }
}

static void t_string_ids_echo_as_strings_with_escapes_and_non_ascii(ctest_t *t) {
    const core_str_t ids[] = {
        bytes("", 0),  str("abc"),   str("a\"b\\c"),   str("\n\t\r\x01\x1f"), bytes("x\0y", 3),
        str("123"),    str("\x7f/"), str("\xc3\xa9\xe6\x97\xa5\xf0\x9f\x98\x80"), bytes(NULL, 0),
    };
    for (size_t k = 0; k < sizeof ids / sizeof ids[0]; k++) {
        jsonrpc_id_t id = str_id(ids[k]);
        echo_error_and_check(t, &id);
        echo_result_and_check(t, &id);
    }
}

static void t_null_none_or_unknown_kind_id_echoes_null(ctest_t *t) {
    jsonrpc_id_t none = kind_id(JSONRPC_ID_NONE);
    jsonrpc_id_t unknown = kind_id((jsonrpc_id_kind_t)3);
    echo_error_and_check(t, NULL);
    echo_error_and_check(t, &none);
    echo_error_and_check(t, &unknown);
    echo_result_and_check(t, NULL);
    echo_result_and_check(t, &none);
}

static void t_null_id_error_has_the_exact_bytes(ctest_t *t) {
    static const char want[] = "{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32700,\"message\":\"Parse error\"}}";
    core_str_t got;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, NULL, JSONRPC_PARSE_ERROR, str("Parse error"), NULL, 0);
    got = core_buf_str(&g_buf);
    CHECK_EQ_MEM(t, got.ptr, got.len, want, sizeof want - 1u);
    (void)check_error(t, NULL, JSONRPC_PARSE_ERROR, str("Parse error"));
}

static void t_error_codes_and_messages_round_trip(ctest_t *t) {
    static const int32_t codes[] = {JSONRPC_PARSE_ERROR, JSONRPC_INVALID_REQUEST, -32601, -32602, -32603,
                                    -32022, -32020, 0, INT32_MIN, INT32_MAX};
    jsonrpc_id_t id = int_id(9);
    core_str_t msg = str("bad \"thing\"\\\n\xc3\xa9");
    for (size_t k = 0; k < sizeof codes / sizeof codes[0]; k++) {
        CHECK(t, fresh_writer(sizeof g_out));
        jsonrpc_error(&g_w, &id, codes[k], msg, NULL, 0);
        (void)check_error(t, &id, codes[k], msg);
    }
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -1, bytes(NULL, 0), NULL, 0);
    (void)check_error(t, &id, -1, bytes(NULL, 0));
}

static void t_data_supported_lists_every_version_in_order(ctest_t *t) {
    const core_str_t sup[] = {str("2026-07-28"), str("2025-11-25"), str("q\"\\\x01"), bytes("", 0)};
    jsonrpc_id_t id = str_id(str("v"));
    const json_value_t *err, *data, *list;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -32022, str("Unsupported protocol version"), sup, 4);
    err = check_error(t, &id, -32022, str("Unsupported protocol version"));
    CHECK_EQ_U64(t, json_len(err), 3);
    CHECK(t, core_str_eq(json_key_at(err, 2), str("data")));
    data = json_obj_get(err, str("data"));
    CHECK_EQ_I64(t, json_type(data), JSON_OBJECT);
    CHECK_EQ_U64(t, json_len(data), 1);
    list = json_obj_get(data, str("supported"));
    CHECK_EQ_I64(t, json_type(list), JSON_ARRAY);
    CHECK_EQ_U64(t, json_len(list), 4);
    for (size_t k = 0; k < 4; k++) {
        check_str_value(t, json_at(list, k), sup[k]);
    }
}

static void t_data_supported_single_entry(ctest_t *t) {
    const core_str_t sup[] = {str("2026-07-28")};
    jsonrpc_id_t id = int_id(1);
    const json_value_t *list;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -32022, str("m"), sup, 1);
    list = json_obj_get(json_obj_get(check_error(t, &id, -32022, str("m")), str("data")), str("supported"));
    CHECK_EQ_U64(t, json_len(list), 1);
    check_str_value(t, json_at(list, 0), sup[0]);
}

static void t_no_list_or_empty_list_writes_no_data(ctest_t *t) {
    const core_str_t sup[] = {str("x")};
    jsonrpc_id_t id = int_id(2);
    const json_value_t *err;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -32600, str("m"), NULL, 3);
    err = check_error(t, &id, -32600, str("m"));
    CHECK_EQ_U64(t, json_len(err), 2);
    CHECK(t, json_obj_get(err, str("data")) == NULL);
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -32600, str("m"), sup, 0);
    err = check_error(t, &id, -32600, str("m"));
    CHECK_EQ_U64(t, json_len(err), 2);
}

static void t_error_with_data_has_the_exact_bytes(ctest_t *t) {
    static const char want[] = "{\"jsonrpc\":\"2.0\",\"id\":\"a\\\"b\",\"error\":{\"code\":-32022,\"message\":\"m\","
                               "\"data\":{\"supported\":[\"x\",\"y\"]}}}";
    const core_str_t sup[] = {str("x"), str("y")};
    jsonrpc_id_t id = str_id(str("a\"b"));
    core_str_t got;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -32022, str("m"), sup, 2);
    got = core_buf_str(&g_buf);
    CHECK_EQ_MEM(t, got.ptr, got.len, want, sizeof want - 1u);
}

static void t_result_carries_the_value_the_caller_wrote(ctest_t *t) {
    static const char want[] = "{\"jsonrpc\":\"2.0\",\"id\":-7,\"result\":{\"tools\":[],\"n\":\"\\u000a\"}}";
    jsonrpc_id_t id = int_id(-7);
    const json_value_t *res;
    core_str_t got;
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_result_begin(&g_w, &id);
    json_w_begin_object(&g_w);
    json_w_key(&g_w, str("tools"));
    json_w_begin_array(&g_w);
    json_w_end_array(&g_w);
    json_w_key(&g_w, str("n"));
    json_w_string(&g_w, str("\n"));
    json_w_end_object(&g_w);
    jsonrpc_result_end(&g_w);
    got = core_buf_str(&g_buf);
    CHECK_EQ_MEM(t, got.ptr, got.len, want, sizeof want - 1u);
    res = json_obj_get(parse_back(t), str("result"));
    CHECK_EQ_I64(t, json_type(json_obj_get(res, str("tools"))), JSON_ARRAY);
    check_str_value(t, json_obj_get(res, str("n")), str("\n"));
}

static void t_result_of_each_value_kind_parses_back(ctest_t *t) {
    jsonrpc_id_t id = str_id(str("r"));
    for (int kind = 0; kind < 3; kind++) {
        const json_value_t *res;
        CHECK(t, fresh_writer(sizeof g_out));
        jsonrpc_result_begin(&g_w, &id);
        if (kind == 0) {
            json_w_null(&g_w);
        } else if (kind == 1) {
            json_w_string(&g_w, str("ok"));
        } else {
            json_w_bool(&g_w, true);
        }
        jsonrpc_result_end(&g_w);
        res = json_obj_get(parse_back(t), str("result"));
        CHECK_EQ_I64(t, json_type(res), kind == 0 ? JSON_NULL : kind == 1 ? JSON_STRING : JSON_BOOL);
    }
}

static void t_result_without_a_value_fails_the_writer(ctest_t *t) {
    jsonrpc_id_t id = int_id(1);
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_result_begin(&g_w, &id);
    CHECK(t, json_w_ok(&g_w));
    CHECK(t, !json_w_done(&g_w));
    jsonrpc_result_end(&g_w);
    CHECK(t, !json_w_ok(&g_w));
}

static void t_responses_can_be_array_elements(ctest_t *t) {
    jsonrpc_id_t a = int_id(1);
    jsonrpc_id_t b = str_id(str("2"));
    const json_value_t *root;
    CHECK(t, fresh_writer(sizeof g_out));
    json_w_begin_array(&g_w);
    jsonrpc_error(&g_w, &a, -32601, str("Method not found"), NULL, 0);
    jsonrpc_result_begin(&g_w, &b);
    json_w_u64(&g_w, 3);
    jsonrpc_result_end(&g_w);
    json_w_end_array(&g_w);
    root = parse_back(t);
    CHECK_EQ_U64(t, json_len(root), 2);
    check_envelope(t, json_at(root, 0), &a, "error");
    check_envelope(t, json_at(root, 1), &b, "result");
}

static void t_writing_where_no_value_is_allowed_fails_the_writer(ctest_t *t) {
    jsonrpc_id_t id = int_id(1);
    CHECK(t, fresh_writer(sizeof g_out));
    json_w_begin_object(&g_w);
    jsonrpc_error(&g_w, &id, -1, str("m"), NULL, 0);
    CHECK(t, !json_w_ok(&g_w));
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -1, str("m"), NULL, 0);
    CHECK(t, json_w_done(&g_w));
    jsonrpc_result_begin(&g_w, &id);
    CHECK(t, !json_w_ok(&g_w));
}

static void t_invalid_utf8_in_message_or_list_fails_the_writer(ctest_t *t) {
    const core_str_t sup[] = {str("ok"), str("\xc3\x28")};
    jsonrpc_id_t id = int_id(1);
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -1, str("\xff"), NULL, 0);
    CHECK(t, !json_w_ok(&g_w));
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -1, str("m"), sup, 2);
    CHECK(t, !json_w_ok(&g_w));
    CHECK(t, fresh_writer(sizeof g_out));
    jsonrpc_error(&g_w, &id, -1, bytes(NULL, 2), NULL, 0);
    CHECK(t, !json_w_ok(&g_w));
}

static void t_null_or_failed_writer_writes_nothing(ctest_t *t) {
    jsonrpc_id_t id = int_id(1);
    jsonrpc_error(NULL, &id, -1, str("m"), NULL, 0);
    jsonrpc_result_begin(NULL, &id);
    jsonrpc_result_end(NULL);
    CHECK(t, !json_w_ok(NULL));
    CHECK(t, core_buf_init(&g_buf, g_out, sizeof g_out));
    CHECK(t, !json_w_init(&g_w, NULL));
    jsonrpc_error(&g_w, &id, -1, str("m"), NULL, 0);
    CHECK(t, !json_w_ok(&g_w));
    CHECK_EQ_U64(t, core_buf_len(&g_buf), 0);
}

CTEST_SUITE("jsonrpc_write",
            {"int_ids_at_the_int64_boundaries_echo_as_numbers", t_int_ids_at_the_int64_boundaries_echo_as_numbers},
            {"string_ids_echo_as_strings_with_escapes_and_non_ascii",
             t_string_ids_echo_as_strings_with_escapes_and_non_ascii},
            {"null_none_or_unknown_kind_id_echoes_null", t_null_none_or_unknown_kind_id_echoes_null},
            {"null_id_error_has_the_exact_bytes", t_null_id_error_has_the_exact_bytes},
            {"error_codes_and_messages_round_trip", t_error_codes_and_messages_round_trip},
            {"data_supported_lists_every_version_in_order", t_data_supported_lists_every_version_in_order},
            {"data_supported_single_entry", t_data_supported_single_entry},
            {"no_list_or_empty_list_writes_no_data", t_no_list_or_empty_list_writes_no_data},
            {"error_with_data_has_the_exact_bytes", t_error_with_data_has_the_exact_bytes},
            {"result_carries_the_value_the_caller_wrote", t_result_carries_the_value_the_caller_wrote},
            {"result_of_each_value_kind_parses_back", t_result_of_each_value_kind_parses_back},
            {"result_without_a_value_fails_the_writer", t_result_without_a_value_fails_the_writer},
            {"responses_can_be_array_elements", t_responses_can_be_array_elements},
            {"writing_where_no_value_is_allowed_fails_the_writer",
             t_writing_where_no_value_is_allowed_fails_the_writer},
            {"invalid_utf8_in_message_or_list_fails_the_writer", t_invalid_utf8_in_message_or_list_fails_the_writer},
            {"null_or_failed_writer_writes_nothing", t_null_or_failed_writer_writes_nothing})
