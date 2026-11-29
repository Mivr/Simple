#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

enum { ARENA_BYTES = 262144, BODY_BYTES = 65536, PHRASE_BYTES = 128 };

static char g_arena_bytes[ARENA_BYTES];
static char g_body_bytes[BODY_BYTES];
static char g_text_bytes[RTFX_TEXT_CAP];
static char g_phrase_bytes[PHRASE_BYTES];

static const char *const k_names[REQTOOL_N_TOOLS] = {"request_feature", "report_bug", "list_requests",
                                                     "get_request", "comment_on_request", "edit_request",
                                                     "withdraw_request", "set_request_status"};
static const char *const k_titles[REQTOOL_N_TOOLS] = {"Request a feature", "Report a bug", "List requests",
                                                      "Show a request", "Comment on a request", "Edit a request",
                                                      "Withdraw a request", "Set the status of a request"};
static const uint8_t k_flags[REQTOOL_N_TOOLS] = {0, 0, MCP_TOOL_READ_ONLY, MCP_TOOL_READ_ONLY, 0, 0,
                                                 MCP_TOOL_DESTRUCTIVE, 0};

static const mcp_tool_t *tool(size_t index) {
    return &reqtool_toolset.tools[index];
}

static bool same(core_str_t got, const char *want) {
    return core_str_eq(got, core_str_from_cstr(want));
}

static core_str_t phrase(const char *before, uint64_t limit, const char *after) {
    core_buf_t out;
    core_buf_init(&out, g_phrase_bytes, sizeof g_phrase_bytes);
    core_buf_put_str(&out, core_str_from_cstr(before));
    core_buf_put_u64(&out, limit);
    core_buf_put_str(&out, core_str_from_cstr(after));
    return core_buf_str(&out);
}

static bool says(core_str_t text, const char *before, uint64_t limit, const char *after) {
    return core_str_find(text, phrase(before, limit, after)) != CORE_NPOS;
}

static bool whole_text(core_str_t text) {
    return text.len > 0 && memchr(text.ptr, '\0', text.len) == NULL;
}

static void t_the_toolset_has_eight_tools_in_their_fixed_order(ctest_t *test) {
    size_t at;
    CHECK(test, strcmp(reqtool_toolset.name, "reqtool") == 0);
    CHECK_EQ_U64(test, reqtool_toolset.n_tools, REQTOOL_N_TOOLS);
    CHECK_EQ_U64(test, REQTOOL_N_TOOLS, 8);
    CHECK_EQ_U64(test, reqtool_toolset.ctx_bytes, sizeof(reqtool_ctx_t));
    for (at = 0; at < REQTOOL_N_TOOLS; at++) {
        CHECK(test, same(tool(at)->name, k_names[at]));
        CHECK(test, same(tool(at)->title, k_titles[at]));
        CHECK_EQ_U64(test, tool(at)->flags, k_flags[at]);
        CHECK(test, tool(at)->call != NULL);
    }
}

static void t_descriptions_and_schemas_are_whole_texts_and_schemas_parse(ctest_t *test) {
    core_arena_t arena;
    const json_value_t *root;
    size_t at;
    for (at = 0; at < REQTOOL_N_TOOLS; at++) {
        core_arena_init(&arena, g_arena_bytes, sizeof g_arena_bytes);
        CHECK(test, whole_text(tool(at)->description));
        CHECK(test, whole_text(tool(at)->input_schema));
        CHECK_EQ_U64(test, json_parse(&arena, tool(at)->input_schema, NULL, &root, NULL), JSON_OK);
        CHECK(test, json_obj_get(root, core_str_from_cstr("properties")) != NULL);
    }
}

static void t_descriptions_state_the_limits_of_the_constants(ctest_t *test) {
    CHECK(test, says(tool(REQTOOL_REQUEST_FEATURE)->description, "(at most ", REQUESTS_TITLE_MAX, " bytes of UTF-8)"));
    CHECK(test, says(tool(REQTOOL_REQUEST_FEATURE)->description, "(at most ", REQUESTS_BODY_MAX, " bytes)."));
    CHECK(test, says(tool(REQTOOL_REPORT_BUG)->description, "(at most ", REQUESTS_TITLE_MAX, " bytes of UTF-8)"));
    CHECK(test, says(tool(REQTOOL_REPORT_BUG)->description, "(at most ", REQUESTS_BODY_MAX, " bytes)."));
    CHECK(test, says(tool(REQTOOL_LIST_REQUESTS)->description, "bug reports, ", REQTOOL_PAGE, " per call,"));
    CHECK(test, says(tool(REQTOOL_LIST_REQUESTS)->description, "(created in the last ", REQTOOL_RECENT_S / 86400,
                     " days)"));
    CHECK(test, says(tool(REQTOOL_GET_REQUEST)->description, "the latest ", REQTOOL_CHANGES_SHOWN, " status"));
    CHECK(test, says(tool(REQTOOL_GET_REQUEST)->description, "at most ", REQTOOL_COMMENTS_PAGE, ";"));
    CHECK(test, says(tool(REQTOOL_COMMENT_ON_REQUEST)->description, "at most ", REQUESTS_COMMENT_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_EDIT_REQUEST)->description, "title (at most ", REQUESTS_TITLE_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_EDIT_REQUEST)->description, "body (at most ", REQUESTS_BODY_MAX, " bytes;"));
    CHECK(test, says(tool(REQTOOL_WITHDRAW_REQUEST)->description, "(at most ", REQUESTS_NOTE_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_SET_REQUEST_STATUS)->description, "(at most ", REQUESTS_NOTE_MAX, " bytes"));
}

static void t_schemas_state_the_limits_of_the_constants(ctest_t *test) {
    CHECK(test, says(tool(REQTOOL_REQUEST_FEATURE)->input_schema, "at most ", REQUESTS_TITLE_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_REQUEST_FEATURE)->input_schema, "at most ", REQUESTS_BODY_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_REPORT_BUG)->input_schema, "at most ", REQUESTS_TITLE_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_REPORT_BUG)->input_schema, "at most ", REQUESTS_BODY_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_COMMENT_ON_REQUEST)->input_schema, "at most ", REQUESTS_COMMENT_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_EDIT_REQUEST)->input_schema, "at most ", REQUESTS_TITLE_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_EDIT_REQUEST)->input_schema, "at most ", REQUESTS_BODY_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_WITHDRAW_REQUEST)->input_schema, "at most ", REQUESTS_NOTE_MAX, " bytes"));
    CHECK(test, says(tool(REQTOOL_SET_REQUEST_STATUS)->input_schema, "at most ", REQUESTS_NOTE_MAX, " bytes"));
}

static void t_descriptions_say_times_are_local(ctest_t *test) {
    CHECK(test, core_str_find(tool(REQTOOL_LIST_REQUESTS)->description, core_str_from_cstr("Dates are local time."))
                    != CORE_NPOS);
    CHECK(test, core_str_find(tool(REQTOOL_GET_REQUEST)->description, core_str_from_cstr("Times are local time."))
                    != CORE_NPOS);
    CHECK(test, core_str_find(tool(REQTOOL_LIST_REQUESTS)->description, core_str_from_cstr("UTC")) == CORE_NPOS);
    CHECK(test, core_str_find(tool(REQTOOL_GET_REQUEST)->description, core_str_from_cstr("UTC")) == CORE_NPOS);
}

static bool list_through_mcp(mcp_out_t *out, core_buf_t *body) {
    static const char request[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",\"params\":{}}";
    mcp_toolset_t toolset = {reqtool_toolset.tools, reqtool_toolset.n_tools, NULL};
    mcp_server_t server;
    mcp_in_t in;
    core_arena_t arena;
    core_buf_t text;
    memset(&server, 0, sizeof server);
    memset(&in, 0, sizeof in);
    server.name = core_str_from_cstr("club");
    server.version = core_str_from_cstr("1");
    server.toolsets = &toolset;
    server.n_toolsets = 1;
    in.protocol_version = core_str_from_cstr("2025-11-25");
    in.body = core_str_from_cstr(request);
    core_arena_init(&arena, g_arena_bytes, sizeof g_arena_bytes);
    core_buf_init(&text, g_text_bytes, sizeof g_text_bytes);
    core_buf_init(body, g_body_bytes, sizeof g_body_bytes);
    return mcp_handle(&server, &in, &arena, &text, body, out);
}

static void t_the_mcp_layer_lists_the_tools_with_their_annotations(ctest_t *test) {
    mcp_out_t out;
    core_buf_t body;
    CHECK(test, list_through_mcp(&out, &body));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"name\":\"set_request_status\"")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"readOnlyHint\":true")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("\"destructiveHint\":true")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&body), core_str_from_cstr("-32603")) == CORE_NPOS);
}

static void t_bind_reads_the_four_request_slices_and_the_people_slice(ctest_t *test) {
    const reqtool_ctx_t *ctx;
    CHECK(test, rtfx_open());
    ctx = rtfx_ctx();
    CHECK(test, ctx->requests == club_slice(rtfx_env(), REQUESTS_SLICE_LIST));
    CHECK(test, ctx->bodies == club_slice(rtfx_env(), REQUESTS_SLICE_BODIES));
    CHECK(test, ctx->comments == club_slice(rtfx_env(), REQUESTS_SLICE_COMMENTS));
    CHECK(test, ctx->history == club_slice(rtfx_env(), REQUESTS_SLICE_HISTORY));
    CHECK(test, ctx->people == club_slice(rtfx_env(), CLUB_SLICE_PEOPLE));
    CHECK(test, ctx->requests != NULL && ctx->people != NULL);
    CHECK(test, ctx->env.call == rtfx_env()->call);
    CHECK(test, ctx->env.sink.submit == rtfx_env()->sink.submit);
}

static void t_bind_fails_for_each_missing_slice(ctest_t *test) {
    CHECK(test, !rtfx_open_without(REQUESTS_SLICE_LIST));
    CHECK(test, !rtfx_open_without(REQUESTS_SLICE_BODIES));
    CHECK(test, !rtfx_open_without(REQUESTS_SLICE_COMMENTS));
    CHECK(test, !rtfx_open_without(REQUESTS_SLICE_HISTORY));
    CHECK(test, !rtfx_open_without(CLUB_SLICE_PEOPLE));
    CHECK(test, rtfx_open_without(CLUB_SLICE_CALENDAR));
}

static void t_bind_fails_without_a_context_an_environment_or_a_caller(ctest_t *test) {
    club_env_t env;
    CHECK(test, rtfx_open());
    env = *rtfx_env();
    CHECK(test, !reqtool_toolset.bind(NULL, &env));
    CHECK(test, !reqtool_toolset.bind(rtfx_bind_target(), NULL));
    env.call = NULL;
    CHECK(test, !reqtool_toolset.bind(rtfx_bind_target(), &env));
}

CTEST_SUITE("reqtool_table",
            {"the_toolset_has_eight_tools_in_their_fixed_order", t_the_toolset_has_eight_tools_in_their_fixed_order},
            {"descriptions_and_schemas_are_whole_texts_and_schemas_parse",
             t_descriptions_and_schemas_are_whole_texts_and_schemas_parse},
            {"descriptions_state_the_limits_of_the_constants", t_descriptions_state_the_limits_of_the_constants},
            {"schemas_state_the_limits_of_the_constants", t_schemas_state_the_limits_of_the_constants},
            {"descriptions_say_times_are_local", t_descriptions_say_times_are_local},
            {"the_mcp_layer_lists_the_tools_with_their_annotations",
             t_the_mcp_layer_lists_the_tools_with_their_annotations},
            {"bind_reads_the_four_request_slices_and_the_people_slice",
             t_bind_reads_the_four_request_slices_and_the_people_slice},
            {"bind_fails_for_each_missing_slice", t_bind_fails_for_each_missing_slice},
            {"bind_fails_without_a_context_an_environment_or_a_caller",
             t_bind_fails_without_a_context_an_environment_or_a_caller})
