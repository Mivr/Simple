#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

const mcp_server_t *fx_server(void);
const mcp_server_t *fx_server_bare(void);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
bool fx_has_body(void);
size_t fx_body_len(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_i64_is(const json_value_t *root, const char *path, int64_t want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
json_type_t fx_type(const json_value_t *root, const char *path);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
bool fx_is_error(const json_value_t *root, int64_t code);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_init_head[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\","
                                  "\"params\":{\"protocolVersion\":\"";
static const char k_init_tail[] = "\",\"capabilities\":{},\"clientInfo\":{\"name\":\"ExampleClient\","
                                  "\"version\":\"1\"}}}";

static const json_value_t *initialize_asking(ctest_t *t, const char *version) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, fx_join(k_init_head, version, k_init_tail)));
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_has_body());
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_i64_is(root, "id", 1));
    return root;
}

static void check_initialize_result(ctest_t *t, const json_value_t *root, const char *version) {
    CHECK_EQ_U64(t, fx_len(root, "result"), 4);
    CHECK(t, fx_str_is(root, "result>protocolVersion", version));
    CHECK_EQ_U64(t, fx_len(root, "result>capabilities"), 1);
    CHECK_EQ_I64(t, fx_type(root, "result>capabilities>tools"), JSON_OBJECT);
    CHECK_EQ_U64(t, fx_len(root, "result>capabilities>tools"), 0);
    CHECK_EQ_U64(t, fx_len(root, "result>serverInfo"), 2);
    CHECK(t, fx_str_is(root, "result>serverInfo>name", "example-server"));
    CHECK(t, fx_str_is(root, "result>serverInfo>version", "1.0.0"));
    CHECK(t, fx_str_is(root, "result>instructions", "Use the tools to read example data."));
}

static void t_initialize_with_a_supported_version_answers_that_version(ctest_t *t) {
    check_initialize_result(t, initialize_asking(t, "2025-11-25"), "2025-11-25");
}

static void t_initialize_answers_each_named_legacy_version_with_itself(ctest_t *t) {
    check_initialize_result(t, initialize_asking(t, "2025-06-18"), "2025-06-18");
    check_initialize_result(t, initialize_asking(t, "2025-03-26"), "2025-03-26");
}

static void t_initialize_with_an_unknown_version_answers_the_newest_legacy_version(ctest_t *t) {
    check_initialize_result(t, initialize_asking(t, "2099-01-01"), "2025-11-25");
    check_initialize_result(t, initialize_asking(t, "2024-11-05"), "2025-11-25");
}

static void t_initialize_asking_for_the_modern_version_answers_the_newest_legacy_version(ctest_t *t) {
    check_initialize_result(t, initialize_asking(t, "2026-07-28"), "2025-11-25");
}

static void t_initialize_without_a_version_answers_the_newest_legacy_version(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\"}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":20251125}}",
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":[\"2025-06-18\"]}",
    };
    for (size_t k = 0; k < sizeof bodies / sizeof bodies[0]; k++) {
        CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, bodies[k]));
        CHECK_EQ_I64(t, fx_status(), 200);
        check_initialize_result(t, fx_root(), "2025-11-25");
    }
}

static void t_initialize_ignores_protocol_headers_and_meta(ctest_t *t) {
    static const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\","
                               "\"params\":{\"protocolVersion\":"
                               "\"2025-06-18\","
                               "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\"}}}";
    CHECK(t, fx_post(fx_server(), "1999-01-01", "tools/list", "x", body));
    CHECK_EQ_I64(t, fx_status(), 200);
    check_initialize_result(t, fx_root(), "2025-06-18");
}

static void t_initialize_without_instructions_leaves_the_field_out(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server_bare(), NULL, NULL, NULL, fx_join(k_init_head, "2025-11-25", k_init_tail)));
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK_EQ_U64(t, fx_len(root, "result"), 3);
    CHECK(t, fx_at(root, "result>instructions") == NULL);
    CHECK(t, fx_str_is(root, "result>serverInfo>name", "example-server"));
}

static void t_notifications_initialized_is_accepted_with_202_and_no_body(ctest_t *t) {
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}"));
    CHECK_EQ_I64(t, fx_status(), 202);
    CHECK(t, !fx_has_body());
    CHECK_EQ_U64(t, fx_body_len(), 0);
}

static void t_ping_answers_an_empty_result_and_echoes_a_string_id(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":\"ping-1\",\"method\":\"ping\"}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_str_is(root, "id", "ping-1"));
    CHECK_EQ_I64(t, fx_type(root, "result"), JSON_OBJECT);
    CHECK_EQ_U64(t, fx_len(root, "result"), 0);
}

static void t_requests_without_a_protocol_header_are_served_as_2025_03_26(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/list\",\"params\":{}}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_i64_is(root, "id", 7));
    CHECK_EQ_U64(t, fx_len(root, "result>tools"), 5);
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"ping\"}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_i64_is(fx_root(), "id", 8));
}

static void check_tool_entry(ctest_t *t, const json_value_t *tool, const char *name, size_t members) {
    CHECK(t, fx_str_is(tool, "name", name));
    CHECK_EQ_U64(t, json_len(tool), members);
    CHECK(t, fx_str_is(tool, "inputSchema>type", "object"));
    CHECK_EQ_U64(t, fx_len(tool, "annotations"), 1);
    CHECK(t, fx_bool_is(tool, "annotations>readOnlyHint", true));
}

static void t_tools_list_lists_every_tool_in_table_order_without_modern_fields(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_i64_is(root, "id", 2));
    CHECK_EQ_U64(t, fx_len(root, "result"), 1);
    CHECK_EQ_U64(t, fx_len(root, "result>tools"), 5);
    check_tool_entry(t, fx_at(root, "result>tools>0"), "echo", 5);
    check_tool_entry(t, fx_at(root, "result>tools>1"), "lookup", 3);
    check_tool_entry(t, fx_at(root, "result>tools>2"), "caf\xc3\xa9", 5);
    check_tool_entry(t, fx_at(root, "result>tools>3"), "broken", 3);
    check_tool_entry(t, fx_at(root, "result>tools>4"), "garbled", 3);
}

static void t_tools_call_wraps_the_text_without_result_type(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"echo\","
                     "\"arguments\":{\"q\":1}}}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_i64_is(root, "id", 3));
    CHECK_EQ_U64(t, fx_len(root, "result"), 2);
    CHECK_EQ_U64(t, fx_len(root, "result>content"), 1);
    CHECK_EQ_U64(t, fx_len(root, "result>content>0"), 2);
    CHECK(t, fx_str_is(root, "result>content>0>type", "text"));
    CHECK(t, fx_str_is(root, "result>content>0>text", "{\"q\":1}"));
    CHECK(t, fx_bool_is(root, "result>isError", false));
}

static void t_unknown_method_is_32601_with_status_200(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"does/not_exist\",\"params\":{}}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_error(root, -32601));
    CHECK(t, fx_i64_is(root, "id", 5));
    CHECK_EQ_U64(t, fx_len(root, "error"), 2);
}

static void t_server_discover_without_modern_markers_is_an_unknown_legacy_method(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), NULL, NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":\"d\",\"method\":\"server/discover\"}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_error(root, -32601));
    CHECK(t, fx_str_is(root, "id", "d"));
}

static void t_unsupported_protocol_header_is_400(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), "1999-01-01", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/list\",\"params\":{}}"));
    CHECK_EQ_I64(t, fx_status(), 400);
    root = fx_root();
    CHECK(t, fx_is_error(root, -32022));
    CHECK(t, fx_i64_is(root, "id", 6));
    CHECK_EQ_U64(t, fx_len(root, "error>data>supported"), 4);
}

static void t_unknown_tool_is_32602_with_status_200(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL,
                     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\","
                     "\"params\":{\"name\":\"no_such_tool_exists\",\"arguments\":{}}}"));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_error(root, -32602));
    CHECK(t, fx_i64_is(root, "id", 4));
}

static void t_tools_call_without_a_string_name_is_32602_with_status_200(ctest_t *t) {
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"arguments\":{}}}",
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":7}}",
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\"}",
    };
    for (size_t k = 0; k < sizeof bodies / sizeof bodies[0]; k++) {
        CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, bodies[k]));
        CHECK_EQ_I64(t, fx_status(), 200);
        CHECK(t, fx_is_error(fx_root(), -32602));
    }
}

CTEST_SUITE("mcp_legacy",
            {"initialize_with_a_supported_version_answers_that_version",
             t_initialize_with_a_supported_version_answers_that_version},
            {"initialize_answers_each_named_legacy_version_with_itself",
             t_initialize_answers_each_named_legacy_version_with_itself},
            {"initialize_of_an_unknown_version_answers_the_newest_legacy_one",
             t_initialize_with_an_unknown_version_answers_the_newest_legacy_version},
            {"initialize_of_the_modern_version_answers_the_newest_legacy_one",
             t_initialize_asking_for_the_modern_version_answers_the_newest_legacy_version},
            {"initialize_without_a_version_answers_the_newest_legacy_one",
             t_initialize_without_a_version_answers_the_newest_legacy_version},
            {"initialize_ignores_protocol_headers_and_meta", t_initialize_ignores_protocol_headers_and_meta},
            {"initialize_without_instructions_leaves_the_field_out",
             t_initialize_without_instructions_leaves_the_field_out},
            {"notifications_initialized_is_accepted_with_202_and_no_body",
             t_notifications_initialized_is_accepted_with_202_and_no_body},
            {"ping_answers_an_empty_result_and_echoes_a_string_id",
             t_ping_answers_an_empty_result_and_echoes_a_string_id},
            {"requests_without_a_protocol_header_are_served_as_2025_03_26",
             t_requests_without_a_protocol_header_are_served_as_2025_03_26},
            {"tools_list_lists_every_tool_in_table_order_without_modern_fields",
             t_tools_list_lists_every_tool_in_table_order_without_modern_fields},
            {"tools_call_wraps_the_text_without_result_type", t_tools_call_wraps_the_text_without_result_type},
            {"unknown_method_is_32601_with_status_200", t_unknown_method_is_32601_with_status_200},
            {"server_discover_without_modern_markers_is_unknown_in_legacy",
             t_server_discover_without_modern_markers_is_an_unknown_legacy_method},
            {"unsupported_protocol_header_is_400", t_unsupported_protocol_header_is_400},
            {"unknown_tool_is_32602_with_status_200", t_unknown_tool_is_32602_with_status_200},
            {"tools_call_without_a_string_name_is_32602_with_status_200",
             t_tools_call_without_a_string_name_is_32602_with_status_200})
