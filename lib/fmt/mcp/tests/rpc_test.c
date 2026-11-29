#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

core_str_t fx_s(const char *c);
const mcp_server_t *fx_server(void);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
bool fx_has_body(void);
size_t fx_body_len(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_i64_is(const json_value_t *root, const char *path, int64_t want);
json_type_t fx_type(const json_value_t *root, const char *path);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
bool fx_is_error(const json_value_t *root, int64_t code);
unsigned fx_tool_calls(void);

static void expect_bad_request(ctest_t *t, const char *version, const char *body, int64_t code) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), version, "tools/list", NULL, body));
    CHECK_EQ_I64(t, fx_status(), 400);
    CHECK(t, fx_has_body());
    root = fx_root();
    CHECK(t, fx_is_error(root, code));
    CHECK_EQ_I64(t, fx_type(root, "id"), JSON_NULL);
    CHECK_EQ_U64(t, fx_len(root, "error"), 2);
}

static void t_malformed_json_is_400_with_32700_and_a_null_id(ctest_t *t) {
    expect_bad_request(t, "2025-11-25", "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",", -32700);
    expect_bad_request(t, "2026-07-28", "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",", -32700);
    expect_bad_request(t, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1,\"id\":2,\"method\":\"ping\"}", -32700);
    expect_bad_request(t, NULL, "\xef\xbb\xbf{}", -32700);
}

static void t_empty_body_is_400_with_32700(ctest_t *t) {
    expect_bad_request(t, "2025-11-25", "", -32700);
    expect_bad_request(t, "2026-07-28", "  \r\n", -32700);
}

static void t_json_that_is_not_json_rpc_is_400_with_32600(ctest_t *t) {
    expect_bad_request(t, "2025-11-25", "{\"hello\":\"world\"}", -32600);
    expect_bad_request(t, NULL, "{\"jsonrpc\":\"2.0\",\"method\":7}", -32600);
    expect_bad_request(t, NULL, "{\"jsonrpc\":\"2.0\",\"method\":\"ping\",\"params\":\"x\"}", -32600);
}

static void t_batch_array_is_400_with_32600(ctest_t *t) {
    expect_bad_request(t, "2025-11-25",
                       "[{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",\"params\":{}},"
                       "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}]",
                       -32600);
    expect_bad_request(t, "2026-07-28", "[]", -32600);
}

static void t_scalar_body_is_400_with_32600(ctest_t *t) {
    expect_bad_request(t, NULL, "7", -32600);
    expect_bad_request(t, NULL, "\"ping\"", -32600);
    expect_bad_request(t, NULL, "null", -32600);
}

static void t_invalid_request_echoes_its_valid_id(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, "{\"jsonrpc\":\"1.0\",\"id\":9,\"method\":\"ping\"}"));
    CHECK_EQ_I64(t, fx_status(), 400);
    root = fx_root();
    CHECK(t, fx_is_error(root, -32600));
    CHECK(t, fx_i64_is(root, "id", 9));
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, "{\"id\":\"x\",\"method\":\"ping\"}"));
    CHECK_EQ_I64(t, fx_status(), 400);
    root = fx_root();
    CHECK(t, fx_is_error(root, -32600));
    CHECK(t, fx_str_is(root, "id", "x"));
}

static void t_null_and_fractional_ids_are_invalid_requests(ctest_t *t) {
    expect_bad_request(t, NULL, "{\"jsonrpc\":\"2.0\",\"id\":null,\"method\":\"ping\"}", -32600);
    expect_bad_request(t, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1.5,\"method\":\"ping\"}", -32600);
    expect_bad_request(t, NULL, "{\"jsonrpc\":\"2.0\",\"id\":[1],\"method\":\"ping\"}", -32600);
}

static void ping_with_id(ctest_t *t, const char *id) {
    static char body[256];
    core_str_t head = fx_s("{\"jsonrpc\":\"2.0\",\"method\":\"ping\",\"id\":");
    core_str_t raw = fx_s(id);
    size_t n = 0;
    CHECK(t, head.len + raw.len + 2 <= sizeof body);
    for (size_t k = 0; k < head.len; k++) {
        body[n++] = head.ptr[k];
    }
    for (size_t k = 0; k < raw.len && n + 2 < sizeof body; k++) {
        body[n++] = raw.ptr[k];
    }
    body[n++] = '}';
    body[n] = '\0';
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, body));
    CHECK_EQ_I64(t, fx_status(), 200);
}

static void t_integer_ids_echo_as_integers(ctest_t *t) {
    static const char *const ids[] = {"0", "-1", "9223372036854775807", "-9223372036854775808", "42"};
    static const int64_t want[] = {0, -1, INT64_MAX, INT64_MIN, 42};
    for (size_t k = 0; k < sizeof ids / sizeof ids[0]; k++) {
        const json_value_t *root;
        ping_with_id(t, ids[k]);
        root = fx_root();
        CHECK(t, fx_is_result(root));
        CHECK_EQ_I64(t, fx_type(root, "id"), JSON_NUMBER);
        CHECK(t, fx_i64_is(root, "id", want[k]));
    }
}

static void t_string_ids_echo_as_strings(ctest_t *t) {
    static const char *const ids[] = {"\"7\"", "\"\"", "\"a\\\"b\"", "\"\\u65e5\""};
    static const char *const want[] = {"7", "", "a\"b", "\xe6\x97\xa5"};
    for (size_t k = 0; k < sizeof ids / sizeof ids[0]; k++) {
        const json_value_t *root;
        ping_with_id(t, ids[k]);
        root = fx_root();
        CHECK(t, fx_is_result(root));
        CHECK_EQ_I64(t, fx_type(root, "id"), JSON_STRING);
        CHECK(t, fx_str_is(root, "id", want[k]));
    }
}

static void expect_accepted(ctest_t *t, const char *version, const char *method, const char *body) {
    CHECK(t, fx_post(fx_server(), version, method, NULL, body));
    CHECK_EQ_I64(t, fx_status(), 202);
    CHECK(t, !fx_has_body());
    CHECK_EQ_U64(t, fx_body_len(), 0);
}

static void t_notification_gets_202_and_no_body_in_both_eras(ctest_t *t) {
    expect_accepted(t, "2025-11-25", NULL,
                    "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/cancelled\",\"params\":{\"requestId\":12345}}");
    expect_accepted(t, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}");
    expect_accepted(t, "2026-07-28", "notifications/cancelled",
                    "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/cancelled\",\"params\":{\"_meta\":{"
                    "\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
                    "\"io.modelcontextprotocol/clientCapabilities\":{}}}}");
}

static void t_notification_is_accepted_before_any_header_check(ctest_t *t) {
    expect_accepted(t, "2099-01-01", "something/else", "{\"jsonrpc\":\"2.0\",\"method\":\"tools/list\"}");
    expect_accepted(t, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"method\":\"does/not_exist\",\"params\":[]}");
}

static void t_notification_never_runs_a_tool(ctest_t *t) {
    expect_accepted(t, "2025-11-25", NULL,
                    "{\"jsonrpc\":\"2.0\",\"method\":\"tools/call\",\"params\":{\"name\":\"echo\",\"arguments\":{}}}");
    CHECK_EQ_U64(t, fx_tool_calls(), 0);
}

CTEST_SUITE("mcp_jsonrpc",
            {"malformed_json_is_400_with_32700_and_a_null_id", t_malformed_json_is_400_with_32700_and_a_null_id},
            {"empty_body_is_400_with_32700", t_empty_body_is_400_with_32700},
            {"json_that_is_not_json_rpc_is_400_with_32600", t_json_that_is_not_json_rpc_is_400_with_32600},
            {"batch_array_is_400_with_32600", t_batch_array_is_400_with_32600},
            {"scalar_body_is_400_with_32600", t_scalar_body_is_400_with_32600},
            {"invalid_request_echoes_its_valid_id", t_invalid_request_echoes_its_valid_id},
            {"null_and_fractional_ids_are_invalid_requests", t_null_and_fractional_ids_are_invalid_requests},
            {"integer_ids_echo_as_integers", t_integer_ids_echo_as_integers},
            {"string_ids_echo_as_strings", t_string_ids_echo_as_strings},
            {"notification_gets_202_and_no_body_in_both_eras", t_notification_gets_202_and_no_body_in_both_eras},
            {"notification_is_accepted_before_any_header_check",
             t_notification_is_accepted_before_any_header_check},
            {"notification_never_runs_a_tool", t_notification_never_runs_a_tool})
