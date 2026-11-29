#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

core_str_t fx_s(const char *c);
const mcp_server_t *fx_server(void);
const mcp_server_t *fx_server_bare(void);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
size_t fx_arena_used(void);
core_str_t fx_body(void);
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

static const char k_modern[] = "2026-07-28";
static const char k_meta[] = "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
                             "\"io.modelcontextprotocol/clientInfo\":{\"name\":\"ExampleClient\","
                             "\"version\":\"1.0.0\"},"
                             "\"io.modelcontextprotocol/clientCapabilities\":{}}";

static const json_value_t *modern(ctest_t *t, const char *method, const char *name, const char *head) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server(), k_modern, method, name, fx_join(head, k_meta, "}}")));
    root = fx_root();
    CHECK(t, root != NULL);
    return root;
}

static const json_value_t *discover(ctest_t *t, const mcp_server_t *srv) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":\"discover-1\",\"method\":\"server/discover\",\"params\":{";
    const json_value_t *root;
    CHECK(t, fx_post(srv, k_modern, "server/discover", NULL, fx_join(head, k_meta, "}}")));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_str_is(root, "id", "discover-1"));
    CHECK(t, fx_str_is(root, "result>resultType", "complete"));
    CHECK(t, fx_i64_is(root, "result>ttlMs", 3600000));
    CHECK(t, fx_str_is(root, "result>cacheScope", "public"));
    return root;
}

static void t_server_discover_returns_the_complete_discovery_result(ctest_t *t) {
    const json_value_t *root = discover(t, fx_server());
    CHECK_EQ_U64(t, fx_len(root, "result"), 7);
    CHECK_EQ_U64(t, fx_len(root, "result>supportedVersions"), 4);
    CHECK(t, fx_str_is(root, "result>supportedVersions>0", "2026-07-28"));
    CHECK(t, fx_str_is(root, "result>supportedVersions>1", "2025-11-25"));
    CHECK(t, fx_str_is(root, "result>supportedVersions>2", "2025-06-18"));
    CHECK(t, fx_str_is(root, "result>supportedVersions>3", "2025-03-26"));
    CHECK_EQ_U64(t, fx_len(root, "result>capabilities"), 1);
    CHECK_EQ_I64(t, fx_type(root, "result>capabilities>tools"), JSON_OBJECT);
    CHECK_EQ_U64(t, fx_len(root, "result>capabilities>tools"), 0);
    CHECK_EQ_U64(t, fx_len(root, "result>_meta"), 1);
    CHECK_EQ_U64(t, fx_len(root, "result>_meta>io.modelcontextprotocol/serverInfo"), 2);
    CHECK(t, fx_str_is(root, "result>_meta>io.modelcontextprotocol/serverInfo>name", "example-server"));
    CHECK(t, fx_str_is(root, "result>_meta>io.modelcontextprotocol/serverInfo>version", "1.0.0"));
    CHECK(t, fx_str_is(root, "result>instructions", "Use the tools to read example data."));
}

static void t_server_discover_without_instructions_leaves_the_field_out(ctest_t *t) {
    const json_value_t *root = discover(t, fx_server_bare());
    CHECK_EQ_U64(t, fx_len(root, "result"), 6);
    CHECK(t, fx_at(root, "result>instructions") == NULL);
}

static const json_value_t *tools_list(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{";
    const json_value_t *root = modern(t, "tools/list", NULL, head);
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_i64_is(root, "id", 2));
    return root;
}

static void t_tools_list_adds_result_type_ttl_and_cache_scope(ctest_t *t) {
    const json_value_t *root = tools_list(t);
    CHECK_EQ_U64(t, fx_len(root, "result"), 4);
    CHECK_EQ_U64(t, fx_len(root, "result>tools"), 5);
    CHECK(t, fx_str_is(root, "result>resultType", "complete"));
    CHECK(t, fx_i64_is(root, "result>ttlMs", 300000));
    CHECK(t, fx_str_is(root, "result>cacheScope", "public"));
}

static void t_tools_list_marks_every_tool_read_only(ctest_t *t) {
    const json_value_t *tools = fx_at(tools_list(t), "result>tools");
    CHECK_EQ_U64(t, json_len(tools), 5);
    for (size_t k = 0; k < json_len(tools); k++) {
        CHECK_EQ_U64(t, fx_len(json_at(tools, k), "annotations"), 1);
        CHECK(t, fx_bool_is(json_at(tools, k), "annotations>readOnlyHint", true));
    }
}

static void t_tools_list_writes_title_and_description_only_when_set(ctest_t *t) {
    const json_value_t *root = tools_list(t);
    CHECK(t, fx_str_is(root, "result>tools>0>name", "echo"));
    CHECK(t, fx_str_is(root, "result>tools>0>title", "Echo"));
    CHECK(t, fx_str_is(root, "result>tools>0>description", "Echoes its arguments."));
    CHECK(t, fx_str_is(root, "result>tools>2>title", "Caf\xc3\xa9"));
    CHECK(t, fx_str_is(root, "result>tools>1>name", "lookup"));
    CHECK(t, fx_at(root, "result>tools>1>title") == NULL);
    CHECK(t, fx_at(root, "result>tools>1>description") == NULL);
    CHECK_EQ_U64(t, fx_len(root, "result>tools>1"), 3);
}

static void t_tools_list_reemits_the_input_schema_compactly_field_by_field(ctest_t *t) {
    const json_value_t *s = fx_at(tools_list(t), "result>tools>1>inputSchema");
    core_str_t num = {NULL, 0};
    CHECK_EQ_U64(t, json_len(s), 4);
    CHECK(t, fx_str_is(s, "type", "object"));
    CHECK(t, fx_str_is(s, "properties>q>type", "string"));
    CHECK_EQ_U64(t, fx_len(s, "properties>q>enum"), 2);
    CHECK(t, fx_str_is(s, "properties>q>enum>0", "a"));
    CHECK(t, fx_str_is(s, "properties>q>enum>1", "b"));
    CHECK(t, json_number_text(fx_at(s, "properties>n>minimum"), &num) && core_str_eq(num, fx_s("-1.5e3")));
    CHECK_EQ_I64(t, fx_type(s, "properties>n>nullable"), JSON_NULL);
    CHECK(t, fx_bool_is(s, "properties>n>deprecated", false));
    CHECK(t, fx_str_is(s, "required>0", "q"));
    CHECK(t, fx_bool_is(s, "additionalProperties", false));
    CHECK(t, memchr(fx_body().ptr, '\n', fx_body().len) == NULL);
    CHECK(t, core_str_find(fx_body(), fx_s("\"inputSchema\":{\"type\":\"object\",\"properties\":{\"q\":")) != SIZE_MAX);
}

static void t_tools_call_adds_result_type_complete(ctest_t *t) {
    static const char head[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"echo\",\"arguments\":{},";
    const json_value_t *root = modern(t, "tools/call", "echo", head);
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_i64_is(root, "id", 1));
    CHECK_EQ_U64(t, fx_len(root, "result"), 3);
    CHECK(t, fx_str_is(root, "result>content>0>type", "text"));
    CHECK(t, fx_str_is(root, "result>content>0>text", "{}"));
    CHECK(t, fx_bool_is(root, "result>isError", false));
    CHECK(t, fx_str_is(root, "result>resultType", "complete"));
}

static void t_unknown_method_is_404_with_32601(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"does/not_exist\",\"params\":{";
    const json_value_t *root = modern(t, "does/not_exist", NULL, head);
    CHECK_EQ_I64(t, fx_status(), 404);
    CHECK(t, fx_is_error(root, -32601));
    CHECK(t, fx_i64_is(root, "id", 6));
}

static void t_ping_is_not_a_modern_method(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":\"p\",\"method\":\"ping\",\"params\":{";
    const json_value_t *root = modern(t, "ping", NULL, head);
    CHECK_EQ_I64(t, fx_status(), 404);
    CHECK(t, fx_is_error(root, -32601));
    CHECK(t, fx_str_is(root, "id", "p"));
}

static void t_unknown_tool_is_32602_with_status_400(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":"
                               "\"no_such_tool_exists\",\"arguments\":{},";
    const json_value_t *root = modern(t, "tools/call", "no_such_tool_exists", head);
    CHECK_EQ_I64(t, fx_status(), 400);
    CHECK(t, fx_is_error(root, -32602));
    CHECK(t, fx_i64_is(root, "id", 8));
}

static void t_non_ascii_tool_is_called_by_its_base64_mcp_name(ctest_t *t) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":"
                               "\"caf\\u00e9\",";
    const json_value_t *root = modern(t, "tools/call", "=?base64?Y2Fmw6k=?=", head);
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_str_is(root, "result>content>0>text", "bonjour \"tout\" \\ le\nmonde\x01"));
    CHECK(t, core_str_find(fx_body(), fx_s("bonjour \\\"tout\\\" \\\\ le\\u000amonde\\u0001")) != SIZE_MAX);
}

static void t_requests_are_stateless_and_leave_the_arena_as_found(ctest_t *t) {
    static char first[4096];
    size_t n;
    CHECK(t, tools_list(t) != NULL);
    n = fx_body().len;
    CHECK(t, n > 0 && n < sizeof first);
    memcpy(first, fx_body().ptr, n < sizeof first ? n : 0);
    CHECK_EQ_U64(t, fx_arena_used(), 0);
    CHECK(t, tools_list(t) != NULL);
    CHECK_EQ_MEM(t, fx_body().ptr, fx_body().len, first, n);
    CHECK_EQ_U64(t, fx_arena_used(), 0);
}

CTEST_SUITE("mcp_modern",
            {"server_discover_returns_the_complete_discovery_result",
             t_server_discover_returns_the_complete_discovery_result},
            {"server_discover_without_instructions_leaves_the_field_out",
             t_server_discover_without_instructions_leaves_the_field_out},
            {"tools_list_adds_result_type_ttl_and_cache_scope", t_tools_list_adds_result_type_ttl_and_cache_scope},
            {"tools_list_marks_every_tool_read_only", t_tools_list_marks_every_tool_read_only},
            {"tools_list_writes_title_and_description_only_when_set",
             t_tools_list_writes_title_and_description_only_when_set},
            {"tools_list_reemits_the_input_schema_compactly_field_by_field",
             t_tools_list_reemits_the_input_schema_compactly_field_by_field},
            {"tools_call_adds_result_type_complete", t_tools_call_adds_result_type_complete},
            {"unknown_method_is_404_with_32601", t_unknown_method_is_404_with_32601},
            {"ping_is_not_a_modern_method", t_ping_is_not_a_modern_method},
            {"unknown_tool_is_32602_with_status_400", t_unknown_tool_is_32602_with_status_400},
            {"non_ascii_tool_is_called_by_its_base64_mcp_name", t_non_ascii_tool_is_called_by_its_base64_mcp_name},
            {"requests_are_stateless_and_leave_the_arena_as_found",
             t_requests_are_stateless_and_leave_the_arena_as_found})
