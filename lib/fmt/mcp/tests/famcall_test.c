#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcp/tests/famfx.h"

enum { NEWLINES = 600, ARENA_STEP = 256, ARENA_FULL = 1 << 16 };

void fx_caps(size_t arena, size_t text, size_t body);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
bool fx_is_error(const json_value_t *root, int64_t code);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_legacy[] = "2025-11-25";
static const char k_modern[] = "2026-07-28";
static const char k_call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":";
static const char k_required[] = "action: required; give one of list, add, drop.";
static const char k_give_one[] = "action: give one of list, add, drop.";

static char g_body[8192];

static const json_value_t *called(ctest_t *t, const mcp_server_t *server, const char *params) {
    CHECK(t, fx_post(server, k_legacy, NULL, NULL, fx_join(k_call_head, params, "}")));
    return fx_root();
}

static void expect_text(ctest_t *t, const json_value_t *root, const char *text, bool is_error) {
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_str_is(root, "result>content>0>text", text));
    CHECK(t, fx_bool_is(root, "result>isError", is_error));
}

static void t_an_action_runs_its_tool_without_the_action_argument(ctest_t *t) {
    const json_value_t *root =
        called(t, famfx_server(FAMFX_FINE), "{\"name\":\"things\",\"arguments\":{\"action\":\"list\",\"offset\":3}}");
    expect_text(t, root, "first:{\"offset\":3}", false);
}

static void t_the_other_arguments_reach_the_tool_unchanged_and_in_order(ctest_t *t) {
    const json_value_t *root = called(t, famfx_server(FAMFX_FINE),
                                      "{\"name\":\"things\",\"arguments\":{\"name\":\"x\\n\\\"y\\u00e9\","
                                      "\"action\":\"drop\",\"nested\":{\"a\":[1,{\"b\":null}],\"c\":-0.5e3}}}");
    expect_text(t, root, "second:{\"name\":\"x\\u000a\\\"y\xc3\xa9\",\"nested\":{\"a\":[1,{\"b\":null}],\"c\":-0.5e3}}",
                false);
}

static void t_an_action_alone_gives_the_tool_an_empty_object(ctest_t *t) {
    const json_value_t *root =
        called(t, famfx_server(FAMFX_FINE), "{\"name\":\"pings\",\"arguments\":{\"action\":\"ping\"}}");
    expect_text(t, root, "second:{}", false);
}

static void t_admit_gets_the_indices_of_the_tool_that_runs(ctest_t *t) {
    const json_value_t *root =
        called(t, famfx_admitting(), "{\"name\":\"things\",\"arguments\":{\"action\":\"drop\",\"name\":\"z\"}}");
    expect_text(t, root, "second:{\"name\":\"z\"}", false);
    CHECK_EQ_U64(t, famfx_admit_calls(), 1);
    CHECK_EQ_U64(t, famfx_admitted_toolset(), 1);
    CHECK_EQ_U64(t, famfx_admitted_tool(), 0);
    root = called(t, famfx_admitting(), "{\"name\":\"things\",\"arguments\":{\"action\":\"add\"}}");
    expect_text(t, root, "first:{}", false);
    CHECK_EQ_U64(t, famfx_admitted_toolset(), 0);
    CHECK_EQ_U64(t, famfx_admitted_tool(), 1);
}

static void expect_refused_action(ctest_t *t, const char *params, const char *text) {
    unsigned before = famfx_tool_calls(0) + famfx_tool_calls(1);
    const json_value_t *root = called(t, famfx_admitting(), params);
    expect_text(t, root, text, true);
    CHECK_EQ_U64(t, famfx_admit_calls(), 0);
    CHECK_EQ_U64(t, famfx_tool_calls(0) + famfx_tool_calls(1), before);
}

static void t_a_missing_action_is_a_tool_error_naming_the_actions(ctest_t *t) {
    expect_refused_action(t, "{\"name\":\"things\"}", k_required);
    expect_refused_action(t, "{\"name\":\"things\",\"arguments\":{}}", k_required);
    expect_refused_action(t, "{\"name\":\"things\",\"arguments\":{\"offset\":1}}", k_required);
}

static void t_an_unknown_action_is_a_tool_error_naming_the_actions(ctest_t *t) {
    expect_refused_action(t, "{\"name\":\"things\",\"arguments\":{\"action\":5}}", k_give_one);
    expect_refused_action(t, "{\"name\":\"things\",\"arguments\":{\"action\":\"nope\"}}", k_give_one);
    expect_refused_action(t, "{\"name\":\"things\",\"arguments\":{\"action\":\"\"}}", k_give_one);
    expect_refused_action(t, "{\"name\":\"things\",\"arguments\":{\"action\":\"ping\"}}", k_give_one);
}

static void t_an_old_tool_name_answers_where_it_went(ctest_t *t) {
    expect_refused_action(t, "{\"name\":\"add_thing\",\"arguments\":{}}",
                          "Unknown tool add_thing: it is now the tool things with action add.");
}

static void t_an_unknown_name_is_still_an_rpc_error(ctest_t *t) {
    CHECK(t, fx_is_error(called(t, famfx_server(FAMFX_FINE), "{\"name\":\"nothing\",\"arguments\":{}}"), -32602));
}

static void t_arguments_that_are_not_an_object_are_still_an_rpc_error(ctest_t *t) {
    CHECK(t, fx_is_error(called(t, famfx_server(FAMFX_FINE), "{\"name\":\"things\",\"arguments\":[]}"), -32602));
    CHECK(t, fx_is_error(called(t, famfx_server(FAMFX_FINE), "{\"name\":\"things\",\"arguments\":null}"), -32602));
}

static const char k_modern_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"pings\",\"arguments\":"
    "{\"action\":\"ping\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
    "\"io.modelcontextprotocol/clientCapabilities\":{}}}}";

static void modern_call(ctest_t *t, const char *name_header) {
    CHECK(t, fx_post(famfx_server(FAMFX_FINE), k_modern, "tools/call", name_header, k_modern_call));
}

static void t_the_modern_name_header_names_the_family(ctest_t *t) {
    modern_call(t, "pings");
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK(t, fx_str_is(fx_root(), "result>content>0>text", "second:{}"));
    CHECK(t, fx_str_is(fx_root(), "result>resultType", "complete"));
    modern_call(t, "ping_thing");
    CHECK_EQ_I64(t, fx_status(), 400);
    CHECK(t, fx_is_error(fx_root(), -32020));
}

static const char *many_newlines(void) {
    core_buf_t body;
    if (!core_buf_init(&body, g_body, sizeof g_body)) {
        return "";
    }
    core_buf_put_str(&body, core_str_from_cstr(k_call_head));
    core_buf_put_str(&body, core_str_from_cstr("{\"name\":\"things\",\"arguments\":{\"action\":\"add\",\"name\":\""));
    for (size_t index = 0; index < NEWLINES; index++) {
        core_buf_put_str(&body, core_str_from_cstr("\\n"));
    }
    core_buf_put_str(&body, core_str_from_cstr("\"}}}"));
    return core_buf_overflow(&body) ? "" : core_buf_cstr(&body);
}

static void t_arguments_that_grow_three_times_when_rewritten_still_fit(ctest_t *t) {
    const json_value_t *text;
    core_str_t got = {NULL, 0};
    CHECK(t, fx_post(famfx_server(FAMFX_FINE), k_legacy, NULL, NULL, many_newlines()));
    CHECK_EQ_I64(t, fx_status(), 200);
    text = fx_at(fx_root(), "result>content>0>text");
    CHECK(t, json_get_str(text, &got));
    CHECK_EQ_U64(t, got.len, strlen("first:{\"name\":\"\"}") + 6u * NEWLINES);
}

static void t_every_arena_size_answers_and_never_runs_a_tool_on_failure(ctest_t *t) {
    const char *body =
        fx_join(k_call_head, "{\"name\":\"things\",\"arguments\":{\"action\":\"list\",\"offset\":2}}", "}");
    for (size_t arena = ARENA_STEP; arena <= ARENA_FULL; arena += ARENA_STEP) {
        unsigned before = famfx_tool_calls(0);
        fx_caps(arena, SIZE_MAX, SIZE_MAX);
        CHECK(t, fx_post(famfx_server(FAMFX_FINE), k_legacy, NULL, NULL, body));
        CHECK(t, fx_status() == 200 || fx_status() == 500);
        CHECK_EQ_U64(t, famfx_tool_calls(0), before + (fx_status() == 200 ? 1u : 0u));
    }
    fx_caps(SIZE_MAX, SIZE_MAX, SIZE_MAX);
    expect_text(t, called(t, famfx_server(FAMFX_FINE), "{\"name\":\"things\",\"arguments\":{\"action\":\"list\"}}"),
                "first:{}", false);
}

CTEST_SUITE("mcp_family_calls",
            {"an_action_runs_its_tool_without_the_action_argument",
             t_an_action_runs_its_tool_without_the_action_argument},
            {"the_other_arguments_reach_the_tool_unchanged_and_in_order",
             t_the_other_arguments_reach_the_tool_unchanged_and_in_order},
            {"an_action_alone_gives_the_tool_an_empty_object", t_an_action_alone_gives_the_tool_an_empty_object},
            {"admit_gets_the_indices_of_the_tool_that_runs", t_admit_gets_the_indices_of_the_tool_that_runs},
            {"a_missing_action_is_a_tool_error_naming_the_actions",
             t_a_missing_action_is_a_tool_error_naming_the_actions},
            {"an_unknown_action_is_a_tool_error_naming_the_actions",
             t_an_unknown_action_is_a_tool_error_naming_the_actions},
            {"an_old_tool_name_answers_where_it_went", t_an_old_tool_name_answers_where_it_went},
            {"an_unknown_name_is_still_an_rpc_error", t_an_unknown_name_is_still_an_rpc_error},
            {"arguments_that_are_not_an_object_are_still_an_rpc_error",
             t_arguments_that_are_not_an_object_are_still_an_rpc_error},
            {"the_modern_name_header_names_the_family", t_the_modern_name_header_names_the_family},
            {"arguments_that_grow_three_times_when_rewritten_still_fit",
             t_arguments_that_grow_three_times_when_rewritten_still_fit},
            {"every_arena_size_answers_and_never_runs_a_tool_on_failure",
             t_every_arena_size_answers_and_never_runs_a_tool_on_failure})
