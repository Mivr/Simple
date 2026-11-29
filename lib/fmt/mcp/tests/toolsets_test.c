#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

const mcp_server_t *sfx_server(bool empty_middle);
const mcp_server_t *sfx_server_duplicate(bool across_toolsets);
const mcp_server_t *sfx_server_null_toolsets(void);
unsigned sfx_tool_calls(size_t ctx);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
bool fx_has_body(void);
size_t fx_body_len(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"";

static void expect_listed_in_order(ctest_t *t, bool empty_middle) {
    static const char *const names[] = {"alpha", "beta", "gamma", "delta"};
    const json_value_t *tools;
    CHECK(t, fx_post(sfx_server(empty_middle), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 200);
    tools = fx_at(fx_root(), "result>tools");
    CHECK_EQ_U64(t, json_len(tools), 4);
    for (size_t k = 0; k < 4; k++) {
        CHECK(t, fx_str_is(json_at(tools, k), "name", names[k]));
    }
}

static void t_two_toolsets_list_the_first_toolset_then_the_second(ctest_t *t) { expect_listed_in_order(t, false); }

static void t_an_empty_toolset_in_the_middle_lists_nothing(ctest_t *t) { expect_listed_in_order(t, true); }

static void expect_call_answers(ctest_t *t, bool empty_middle, const char *name, const char *text) {
    const json_value_t *root;
    CHECK(t, fx_post(sfx_server(empty_middle), "2025-11-25", NULL, NULL, fx_join(k_call_head, name, "\"}}")));
    CHECK_EQ_I64(t, fx_status(), 200);
    root = fx_root();
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_str_is(root, "result>content>0>text", text));
    CHECK(t, fx_bool_is(root, "result>isError", false));
}

static void t_each_tool_gets_its_own_toolsets_ctx(ctest_t *t) {
    expect_call_answers(t, false, "beta", "first");
    expect_call_answers(t, false, "gamma", "second");
    expect_call_answers(t, true, "delta", "second");
    expect_call_answers(t, true, "alpha", "first");
    CHECK_EQ_U64(t, sfx_tool_calls(0), 2);
    CHECK_EQ_U64(t, sfx_tool_calls(1), 2);
    CHECK_EQ_U64(t, sfx_tool_calls(2), 0);
}

static void expect_invalid(ctest_t *t, const mcp_server_t *srv, const char *body) {
    CHECK(t, !fx_post(srv, "2025-11-25", NULL, NULL, body));
    CHECK_EQ_I64(t, fx_status(), 500);
    CHECK(t, !fx_has_body());
    CHECK_EQ_U64(t, fx_body_len(), 0);
}

static void t_a_name_twice_in_one_toolset_is_invalid(ctest_t *t) {
    expect_invalid(t, sfx_server_duplicate(false), k_list);
    expect_invalid(t, sfx_server_duplicate(false), fx_join(k_call_head, "beta", "\"}}"));
    CHECK_EQ_U64(t, sfx_tool_calls(0), 0);
}

static void t_a_name_in_two_toolsets_is_invalid(ctest_t *t) {
    expect_invalid(t, sfx_server_duplicate(true), k_list);
    expect_invalid(t, sfx_server_duplicate(true), fx_join(k_call_head, "delta", "\"}}"));
    CHECK_EQ_U64(t, sfx_tool_calls(1), 0);
}

static void t_toolsets_null_with_a_count_is_invalid(ctest_t *t) {
    expect_invalid(t, sfx_server_null_toolsets(), k_list);
}

CTEST_SUITE("mcp_toolsets",
            {"two_toolsets_list_the_first_toolset_then_the_second",
             t_two_toolsets_list_the_first_toolset_then_the_second},
            {"an_empty_toolset_in_the_middle_lists_nothing", t_an_empty_toolset_in_the_middle_lists_nothing},
            {"each_tool_gets_its_own_toolsets_ctx", t_each_tool_gets_its_own_toolsets_ctx},
            {"a_name_twice_in_one_toolset_is_invalid", t_a_name_twice_in_one_toolset_is_invalid},
            {"a_name_in_two_toolsets_is_invalid", t_a_name_in_two_toolsets_is_invalid},
            {"toolsets_null_with_a_count_is_invalid", t_toolsets_null_with_a_count_is_invalid})
