#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

const mcp_server_t *sfx_server(bool empty_middle);
const mcp_server_t *sfx_admitting(const mcp_server_t *srv, bool answer, const char *text);
unsigned sfx_tool_calls(size_t ctx);
unsigned sfx_admit_calls(void);
size_t sfx_admitted_toolset(void);
size_t sfx_admitted_tool(void);
void fx_caps(size_t arena, size_t text, size_t body);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
const json_value_t *fx_root(void);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
bool fx_is_error(const json_value_t *root, int64_t code);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_refusal[] = "Refused: no signed-in caller.";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":";
static const char k_modern_head[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"";
static const char k_modern_tail[] = "\",\"arguments\":{},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":"
                                    "\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}";

static const json_value_t *legacy_call(ctest_t *t, const mcp_server_t *srv, const char *params, uint16_t status) {
    CHECK(t, fx_post(srv, "2025-11-25", NULL, NULL, fx_join(k_call_head, params, "}")));
    CHECK_EQ_I64(t, fx_status(), status);
    return fx_root();
}

static const json_value_t *modern_call(ctest_t *t, const mcp_server_t *srv, const char *name) {
    CHECK(t, fx_post(srv, "2026-07-28", "tools/call", name, fx_join(k_modern_head, name, k_modern_tail)));
    CHECK_EQ_I64(t, fx_status(), 200);
    return fx_root();
}

static void expect_tool_text(ctest_t *t, const json_value_t *root, const char *text, bool is_error) {
    CHECK(t, fx_is_result(root));
    CHECK(t, fx_str_is(root, "result>content>0>text", text));
    CHECK(t, fx_bool_is(root, "result>isError", is_error));
}

static void t_admit_gets_the_indices_of_a_tool_in_the_second_toolset(ctest_t *t) {
    const mcp_server_t *srv = sfx_admitting(sfx_server(true), true, "");
    expect_tool_text(t, legacy_call(t, srv, "{\"name\":\"delta\"}", 200), "second", false);
    CHECK_EQ_U64(t, sfx_admit_calls(), 1);
    CHECK_EQ_U64(t, sfx_admitted_toolset(), 2);
    CHECK_EQ_U64(t, sfx_admitted_tool(), 1);
}

static void t_legacy_refusal_is_a_tool_error_and_the_tool_is_not_called(ctest_t *t) {
    const mcp_server_t *srv = sfx_admitting(sfx_server(false), false, k_refusal);
    const json_value_t *root = legacy_call(t, srv, "{\"name\":\"gamma\",\"arguments\":{}}", 200);
    expect_tool_text(t, root, k_refusal, true);
    CHECK_EQ_U64(t, fx_len(root, "result"), 2);
    CHECK_EQ_U64(t, sfx_tool_calls(1), 0);
    CHECK_EQ_U64(t, sfx_admitted_toolset(), 1);
    CHECK_EQ_U64(t, sfx_admitted_tool(), 0);
}

static void t_modern_refusal_is_a_tool_error_and_the_tool_is_not_called(ctest_t *t) {
    const mcp_server_t *srv = sfx_admitting(sfx_server(false), false, k_refusal);
    const json_value_t *root = modern_call(t, srv, "alpha");
    expect_tool_text(t, root, k_refusal, true);
    CHECK(t, fx_str_is(root, "result>resultType", "complete"));
    CHECK_EQ_U64(t, fx_len(root, "result"), 3);
    CHECK_EQ_U64(t, sfx_tool_calls(0), 0);
    CHECK_EQ_U64(t, sfx_admit_calls(), 1);
}

static void t_admitted_call_drops_the_admit_text_and_answers_the_tools_text(ctest_t *t) {
    const mcp_server_t *srv = sfx_admitting(sfx_server(false), true, "admit wrote this");
    expect_tool_text(t, legacy_call(t, srv, "{\"name\":\"beta\",\"arguments\":{}}", 200), "first", false);
    expect_tool_text(t, modern_call(t, srv, "gamma"), "second", false);
    CHECK_EQ_U64(t, sfx_tool_calls(0), 1);
    CHECK_EQ_U64(t, sfx_tool_calls(1), 1);
}

static void t_admit_text_overflowing_text_scratch_is_500_and_runs_nothing(ctest_t *t) {
    fx_caps(SIZE_MAX, 16, SIZE_MAX);
    CHECK(t, fx_is_error(legacy_call(t, sfx_admitting(sfx_server(false), false, "a refusal longer than sixteen bytes"),
                                     "{\"name\":\"alpha\"}", 500),
                         -32603));
    CHECK(t, fx_is_error(legacy_call(t, sfx_admitting(sfx_server(false), true, "an admission longer than sixteen"),
                                     "{\"name\":\"alpha\"}", 500),
                         -32603));
    CHECK_EQ_U64(t, sfx_tool_calls(0), 0);
}

static void t_admit_text_that_is_not_utf8_is_500(ctest_t *t) {
    const mcp_server_t *srv = sfx_admitting(sfx_server(false), false, "Refused: \xc3 bad");
    CHECK(t, fx_is_error(legacy_call(t, srv, "{\"name\":\"alpha\"}", 500), -32603));
    CHECK_EQ_U64(t, sfx_tool_calls(0), 0);
}

static void t_no_admit_for_an_unknown_tool_bad_arguments_or_tools_list(ctest_t *t) {
    const mcp_server_t *srv = sfx_admitting(sfx_server(true), false, k_refusal);
    CHECK(t, fx_is_error(legacy_call(t, srv, "{\"name\":\"omega\",\"arguments\":{}}", 200), -32602));
    CHECK(t, fx_is_error(legacy_call(t, srv, "{\"name\":\"alpha\",\"arguments\":[]}", 200), -32602));
    CHECK(t, fx_is_error(legacy_call(t, srv, "{\"name\":7}", 200), -32602));
    CHECK(t, fx_post(srv, "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK_EQ_U64(t, fx_len(fx_root(), "result>tools"), 4);
    CHECK_EQ_U64(t, sfx_admit_calls(), 0);
    CHECK_EQ_U64(t, sfx_tool_calls(0), 0);
}

CTEST_SUITE("mcp_admit",
            {"admit_gets_the_indices_of_a_tool_in_the_second_toolset",
             t_admit_gets_the_indices_of_a_tool_in_the_second_toolset},
            {"legacy_refusal_is_a_tool_error_and_the_tool_is_not_called",
             t_legacy_refusal_is_a_tool_error_and_the_tool_is_not_called},
            {"modern_refusal_is_a_tool_error_and_the_tool_is_not_called",
             t_modern_refusal_is_a_tool_error_and_the_tool_is_not_called},
            {"admitted_call_drops_the_admit_text_and_answers_the_tools_text",
             t_admitted_call_drops_the_admit_text_and_answers_the_tools_text},
            {"admit_text_overflowing_text_scratch_is_500_and_runs_nothing",
             t_admit_text_overflowing_text_scratch_is_500_and_runs_nothing},
            {"admit_text_that_is_not_utf8_is_500", t_admit_text_that_is_not_utf8_is_500},
            {"no_admit_for_an_unknown_tool_bad_arguments_or_tools_list",
             t_no_admit_for_an_unknown_tool_bad_arguments_or_tools_list})
