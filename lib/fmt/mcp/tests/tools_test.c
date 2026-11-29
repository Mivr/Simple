#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

const mcp_server_t *fx_server(void);
const mcp_server_t *fx_server_with_schema(const char *schema);
const mcp_server_t *fx_server_without_call(void);
const mcp_server_t *fx_server_bare(void);
void fx_caps(size_t arena, size_t text, size_t body);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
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
unsigned fx_tool_calls(void);
bool fx_tool_saw_ctx(void);

static const char k_call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"tools/call\",\"params\":";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";

static const json_value_t *call(ctest_t *t, const mcp_server_t *srv, const char *params, uint16_t status) {
    const json_value_t *root;
    CHECK(t, fx_post(srv, "2025-11-25", NULL, NULL, fx_join(k_call_head, params, "}")));
    CHECK_EQ_I64(t, fx_status(), status);
    root = fx_root();
    CHECK(t, root != NULL);
    CHECK(t, fx_i64_is(root, "id", 11));
    return root;
}

static void expect_text(ctest_t *t, const json_value_t *root, const char *text, bool is_error) {
    CHECK(t, fx_is_result(root));
    CHECK_EQ_U64(t, fx_len(root, "result"), 2);
    CHECK_EQ_U64(t, fx_len(root, "result>content"), 1);
    CHECK_EQ_U64(t, fx_len(root, "result>content>0"), 2);
    CHECK(t, fx_str_is(root, "result>content>0>type", "text"));
    CHECK(t, fx_str_is(root, "result>content>0>text", text));
    CHECK(t, fx_bool_is(root, "result>isError", is_error));
}

static void expect_internal_error(ctest_t *t, const json_value_t *root) {
    CHECK(t, fx_is_error(root, -32603));
    CHECK_EQ_U64(t, fx_len(root, "error"), 2);
}

static void t_echo_tool_receives_its_arguments_object(ctest_t *t) {
    expect_text(t, call(t, fx_server(), "{\"name\":\"echo\",\"arguments\":{\"q\":\"x\",\"n\":[1,2.5,null]}}", 200),
                "{\"q\":\"x\",\"n\":[1,2.5,null]}", false);
    CHECK_EQ_U64(t, fx_tool_calls(), 1);
}

static void t_absent_arguments_reach_the_tool_as_null(ctest_t *t) {
    expect_text(t, call(t, fx_server(), "{\"name\":\"echo\"}", 200), "absent", false);
}

static void t_arguments_that_are_not_an_object_are_32602_and_run_nothing(ctest_t *t) {
    static const char *const params[] = {
        "{\"name\":\"echo\",\"arguments\":[]}",
        "{\"name\":\"echo\",\"arguments\":\"q\"}",
        "{\"name\":\"echo\",\"arguments\":null}",
        "{\"name\":\"echo\",\"arguments\":1}",
    };
    for (size_t k = 0; k < sizeof params / sizeof params[0]; k++) {
        CHECK(t, fx_is_error(call(t, fx_server(), params[k], 200), -32602));
    }
    CHECK_EQ_U64(t, fx_tool_calls(), 0);
}

static void t_tool_receives_the_server_tool_ctx(ctest_t *t) {
    expect_text(t, call(t, fx_server(), "{\"name\":\"lookup\",\"arguments\":{\"q\":\"a\"}}", 200), "found: a", false);
    CHECK(t, fx_tool_saw_ctx());
}

static void t_tool_level_error_is_a_result_with_is_error_true(ctest_t *t) {
    expect_text(t, call(t, fx_server(), "{\"name\":\"lookup\",\"arguments\":{\"q\":\"missing\"}}", 200),
                "no such entry", true);
    expect_text(t, call(t, fx_server(), "{\"name\":\"lookup\"}", 200), "no such entry", true);
}

static void t_tool_text_is_escaped_and_decodes_back_exactly(ctest_t *t) {
    static const char want[] = "found: a\"b\\c\n\0\xe6\x97\xa5";
    core_str_t text = {NULL, 0};
    const json_value_t *root =
        call(t, fx_server(), "{\"name\":\"lookup\",\"arguments\":{\"q\":\"a\\\"b\\\\c\\n\\u0000\\u65e5\"}}", 200);
    CHECK(t, fx_is_result(root));
    CHECK(t, json_get_str(fx_at(root, "result>content>0>text"), &text));
    CHECK_EQ_MEM(t, text.ptr, text.len, want, sizeof want - 1);
    CHECK(t, fx_bool_is(root, "result>isError", false));
}

static void t_tool_returning_false_is_an_internal_error_500(ctest_t *t) {
    expect_internal_error(t, call(t, fx_server(), "{\"name\":\"broken\",\"arguments\":{}}", 500));
    CHECK_EQ_U64(t, fx_tool_calls(), 1);
}

static void t_tool_text_overflowing_text_scratch_is_500(ctest_t *t) {
    fx_caps(SIZE_MAX, 8, SIZE_MAX);
    expect_internal_error(t, call(t, fx_server(), "{\"name\":\"echo\",\"arguments\":{\"long\":\"enough\"}}", 500));
    expect_text(t, call(t, fx_server(), "{\"name\":\"echo\",\"arguments\":{\"a\":1}}", 200), "{\"a\":1}", false);
}

static void t_tool_text_that_is_not_utf8_is_500(ctest_t *t) {
    expect_internal_error(t, call(t, fx_server(), "{\"name\":\"garbled\",\"arguments\":{}}", 500));
}

static void t_tool_without_a_call_function_is_500(ctest_t *t) {
    expect_internal_error(t, call(t, fx_server_without_call(), "{\"name\":\"nocall\"}", 500));
}

static void t_unknown_tool_is_32602_and_runs_nothing(ctest_t *t) {
    CHECK(t, fx_is_error(call(t, fx_server(), "{\"name\":\"ECHO\",\"arguments\":{}}", 200), -32602));
    CHECK(t, fx_is_error(call(t, fx_server_bare(), "{\"name\":\"echo\"}", 200), -32602));
    CHECK_EQ_U64(t, fx_tool_calls(), 0);
}

static void expect_list_failure(ctest_t *t, const char *schema) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server_with_schema(schema), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 500);
    root = fx_root();
    expect_internal_error(t, root);
    CHECK(t, fx_i64_is(root, "id", 2));
}

static void t_schema_that_is_not_json_is_500(ctest_t *t) {
    expect_list_failure(t, "{\"type\":");
    expect_list_failure(t, "");
    expect_list_failure(t, "{\"type\":\"object\"} x");
    expect_list_failure(t, "{\"type\":\"object\"}{\"type\":\"object\"}");
    expect_list_failure(t, "{\"type\":\"object\",\"type\":\"object\"}");
}

static void t_schema_that_is_not_an_object_schema_is_500(ctest_t *t) {
    expect_list_failure(t, "[]");
    expect_list_failure(t, "\"object\"");
    expect_list_failure(t, "{}");
    expect_list_failure(t, "{\"type\":\"string\"}");
    expect_list_failure(t, "{\"type\":[\"object\"]}");
}

static const char *nested_schema(size_t arrays) {
    static char text[512];
    static const char head[] = "{\"type\":\"object\",\"x\":";
    size_t n = 0;
    for (size_t k = 0; head[k] != '\0'; k++) {
        text[n++] = head[k];
    }
    for (size_t k = 0; k < arrays && n < 200; k++) {
        text[n++] = '[';
    }
    for (size_t k = 0; k < arrays && n < 400; k++) {
        text[n++] = ']';
    }
    text[n++] = '}';
    text[n] = '\0';
    return text;
}

static void t_schema_nested_up_to_sixty_levels_is_listed(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server_with_schema(nested_schema(59)), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK_EQ_I64(t, fx_type(root, "result>tools>0>inputSchema>x>0>0>0"), JSON_ARRAY);
}

static void t_schema_nested_deeper_than_sixty_levels_is_500(ctest_t *t) {
    expect_list_failure(t, nested_schema(60));
}

static void t_tools_call_does_not_read_the_schema(ctest_t *t) {
    const mcp_server_t *srv = fx_server_with_schema("not json");
    expect_text(t, call(t, srv, "{\"name\":\"only\",\"arguments\":{}}", 200), "{}", false);
}

static void t_empty_tool_table_lists_no_tools(ctest_t *t) {
    const json_value_t *root;
    CHECK(t, fx_post(fx_server_bare(), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK_EQ_I64(t, fx_type(root, "result>tools"), JSON_ARRAY);
    CHECK_EQ_U64(t, fx_len(root, "result>tools"), 0);
}

CTEST_SUITE("mcp_tools", {"echo_tool_receives_its_arguments_object", t_echo_tool_receives_its_arguments_object},
            {"absent_arguments_reach_the_tool_as_null", t_absent_arguments_reach_the_tool_as_null},
            {"arguments_that_are_not_an_object_are_32602_and_run_nothing",
             t_arguments_that_are_not_an_object_are_32602_and_run_nothing},
            {"tool_receives_the_server_tool_ctx", t_tool_receives_the_server_tool_ctx},
            {"tool_level_error_is_a_result_with_is_error_true", t_tool_level_error_is_a_result_with_is_error_true},
            {"tool_text_is_escaped_and_decodes_back_exactly", t_tool_text_is_escaped_and_decodes_back_exactly},
            {"tool_returning_false_is_an_internal_error_500", t_tool_returning_false_is_an_internal_error_500},
            {"tool_text_overflowing_text_scratch_is_500", t_tool_text_overflowing_text_scratch_is_500},
            {"tool_text_that_is_not_utf8_is_500", t_tool_text_that_is_not_utf8_is_500},
            {"tool_without_a_call_function_is_500", t_tool_without_a_call_function_is_500},
            {"unknown_tool_is_32602_and_runs_nothing", t_unknown_tool_is_32602_and_runs_nothing},
            {"schema_that_is_not_json_is_500", t_schema_that_is_not_json_is_500},
            {"schema_that_is_not_an_object_schema_is_500", t_schema_that_is_not_an_object_schema_is_500},
            {"schema_nested_up_to_sixty_levels_is_listed", t_schema_nested_up_to_sixty_levels_is_listed},
            {"schema_nested_deeper_than_sixty_levels_is_500", t_schema_nested_deeper_than_sixty_levels_is_500},
            {"tools_call_does_not_read_the_schema", t_tools_call_does_not_read_the_schema},
            {"empty_tool_table_lists_no_tools", t_empty_tool_table_lists_no_tools})
