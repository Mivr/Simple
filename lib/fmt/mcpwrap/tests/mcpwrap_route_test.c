#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { LONG_BODY = 1024 };

static char long_body[LONG_BODY];
static mcpwrap_server bare_view;

static const char rename_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":\"r-1\",\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
    "{\"person\":3,\"action\":\"rename\",\"name\":\"Bo\"}}}";
static const char run_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":\"run\"}}}";

static bool text_is(const core_buf_t *buffer, const char *want) {
    return core_str_eq(core_buf_str(buffer), core_str_from_cstr(want));
}

static mcpwrap_rc routed(const char *body, wrapkit_scratch **used) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, body);
    wrapkit_section_sizes();
    *used = wrapkit_fresh_scratch();
    return mcpwrap_route(wrapkit_view(), &request, &(*used)->out);
}

static const char *call_with_id_of(size_t letters, const char *name) {
    size_t offset = 0;
    memset(long_body, 0, sizeof long_body);
    strcpy(long_body, "{\"jsonrpc\":\"2.0\",\"id\":\"");
    offset = strlen(long_body);
    memset(long_body + offset, 'x', letters);
    strcpy(long_body + offset + letters, "\",\"method\":\"tools/call\",\"params\":{\"name\":\"");
    strcat(long_body, name);
    strcat(long_body, "\",\"arguments\":{\"action\":\"run\"}}}");
    return long_body;
}

static void t_a_call_hands_on_toolset_tool_family_action_arguments_and_id(ctest_t *test) {
    wrapkit_scratch *used = NULL;
    CHECK_EQ_U64(test, routed(rename_call, &used), MCPWRAP_CALL);
    CHECK_EQ_U64(test, used->out.toolset, 1);
    CHECK_EQ_U64(test, used->out.tool, 2);
    CHECK_EQ_U64(test, used->out.family, 0);
    CHECK_EQ_U64(test, used->out.action, 2);
    CHECK(test, text_is(&used->args, "{\"person\":3,\"name\":\"Bo\"}"));
    CHECK(test, text_is(&used->id_text, "\"r-1\""));
    CHECK_EQ_U64(test, core_buf_len(&used->body), 0);
    CHECK_EQ_U64(test, used->out.status.status, 0);
    CHECK(test, !used->out.status.has_body);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static void t_a_call_with_only_an_action_hands_on_an_empty_object(ctest_t *test) {
    wrapkit_scratch *used = NULL;
    CHECK_EQ_U64(test, routed(run_call, &used), MCPWRAP_CALL);
    CHECK(test, text_is(&used->args, "{}"));
    CHECK(test, text_is(&used->id_text, "5"));
    CHECK_EQ_U64(test, used->out.toolset, 2);
    CHECK_EQ_U64(test, used->out.tool, 0);
    CHECK_EQ_U64(test, used->out.family, 2);
    CHECK_EQ_U64(test, used->out.action, 0);
}

static void t_a_request_that_is_not_a_call_leaves_no_call_behind(ctest_t *test) {
    wrapkit_scratch *used = NULL;
    CHECK_EQ_U64(test, routed("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}", &used), MCPWRAP_ANSWERED);
    CHECK(test, text_is(&used->body, "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{}}"));
    CHECK_EQ_U64(test, used->out.status.status, 200);
    CHECK_EQ_U64(test, used->out.toolset, UINT16_MAX);
    CHECK_EQ_U64(test, used->out.family, UINT16_MAX);
    CHECK_EQ_U64(test, core_buf_len(&used->args) + core_buf_len(&used->id_text), 0);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static void t_a_call_whose_id_text_is_256_bytes_is_routed(ctest_t *test) {
    wrapkit_scratch *used = NULL;
    CHECK_EQ_U64(test, routed(call_with_id_of(254, "sync"), &used), MCPWRAP_CALL);
    CHECK_EQ_U64(test, core_buf_len(&used->id_text), MCPWRAP_ID_MAX);
}

static void t_a_call_whose_id_text_is_257_bytes_gets_the_bad_id_answer(ctest_t *test) {
    wrapkit_scratch *used = NULL;
    CHECK_EQ_U64(test, routed(call_with_id_of(255, "sync"), &used), MCPWRAP_ANSWERED);
    CHECK(test, core_str_eq(core_buf_str(&used->body), wrapkit_bad_id_answer()));
    CHECK_EQ_U64(test, used->out.status.status, 400);
    CHECK(test, used->out.status.has_body);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static void t_a_call_whose_id_text_counts_escapes_is_measured_as_written(ctest_t *test) {
    wrapkit_scratch *used = NULL;
    const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"\\n\",\"method\":\"tools/call\",\"params\":{\"name\":\"sync\","
                        "\"arguments\":{\"action\":\"run\"}}}";
    CHECK_EQ_U64(test, routed(body, &used), MCPWRAP_CALL);
    CHECK(test, text_is(&used->id_text, "\"\\u000a\""));
}

static void t_an_unresolved_call_or_a_ping_with_a_long_id_keeps_todays_answer(ctest_t *test) {
    mcp_in_t unknown = wrapkit_in(NULL, NULL, NULL, call_with_id_of(400, "nothing"));
    mcp_in_t ping = wrapkit_in(NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                                 "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                                 "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                                 "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                                 "\",\"method\":\"ping\"}");
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&unknown), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_ANSWERED);
    CHECK_EQ_U64(test, wrapkit_compare(&ping), WRAPKIT_SAME);
    CHECK(test, wrapkit_two_pass().body.len > 262);
}

static void t_the_bad_id_answer_is_mcp_handles_answer_to_an_invalid_request(ctest_t *test) {
    mcp_in_t batch = wrapkit_in(NULL, NULL, NULL, "[]");
    wrapkit_scratch *used = NULL;
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&batch), WRAPKIT_SAME);
    CHECK(test, core_str_eq(wrapkit_one_pass().body, wrapkit_bad_id_answer()));
    CHECK_EQ_U64(test, wrapkit_one_pass().status.status, 400);
    used = wrapkit_fresh_scratch();
    core_buf_put_str(&used->body, core_str_from_cstr("earlier bytes"));
    CHECK(test, mcpwrap_bad_id(&used->out));
    CHECK(test, core_str_eq(core_buf_str(&used->body), wrapkit_bad_id_answer()));
    CHECK_EQ_U64(test, used->out.status.status, 400);
}

static void t_the_bad_id_answer_fails_without_room(ctest_t *test) {
    char storage[16];
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    CHECK(test, !mcpwrap_bad_id(NULL));
    CHECK(test, core_buf_init(&used->body, storage, sizeof storage));
    CHECK(test, !mcpwrap_bad_id(&used->out));
    CHECK_EQ_U64(test, used->out.status.status, 500);
    CHECK(test, !used->out.status.has_body);
    CHECK_EQ_U64(test, core_buf_len(&used->body), 0);
    used->out.body = NULL;
    CHECK(test, !mcpwrap_bad_id(&used->out));
}

static void t_route_fails_on_missing_arguments(ctest_t *test) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, run_call);
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    CHECK_EQ_U64(test, mcpwrap_route(NULL, &request, &used->out), MCPWRAP_FAILED);
    CHECK_EQ_U64(test, used->out.status.status, 500);
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), NULL, &used->out), MCPWRAP_FAILED);
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, NULL), MCPWRAP_FAILED);
    used->out.arena = NULL;
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, &used->out), MCPWRAP_FAILED);
    used = wrapkit_fresh_scratch();
    used->out.id_text = NULL;
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, &used->out), MCPWRAP_FAILED);
}

static void t_route_fails_on_buffers_that_are_not_fresh(ctest_t *test) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, run_call);
    core_buf_t *buffers[4] = {NULL, NULL, NULL, NULL};
    for (size_t index = 0; index < 4; index++) {
        wrapkit_scratch *used = wrapkit_fresh_scratch();
        buffers[0] = &used->text;
        buffers[1] = &used->body;
        buffers[2] = &used->args;
        buffers[3] = &used->id_text;
        core_buf_put_char(buffers[index], 'x');
        CHECK_EQ_U64(test, index * 10u + mcpwrap_route(wrapkit_view(), &request, &used->out),
                     index * 10u + MCPWRAP_FAILED);
        CHECK_EQ_U64(test, used->out.status.status, 500);
    }
}

static void t_route_fails_when_the_arguments_or_the_id_do_not_fit(ctest_t *test) {
    char small[8];
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, rename_call);
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    CHECK(test, core_buf_init(&used->args, small, sizeof small));
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, &used->out), MCPWRAP_FAILED);
    CHECK_EQ_U64(test, used->out.status.status, 500);
    CHECK(test, !used->out.status.has_body);
    CHECK_EQ_U64(test, core_buf_len(&used->body), 0);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
    used = wrapkit_fresh_scratch();
    CHECK(test, core_buf_init(&used->id_text, small, 5));
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, &used->out), MCPWRAP_FAILED);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static void t_a_call_on_a_server_without_families_fails(ctest_t *test) {
    mcp_server_t plain = *wrapkit_oracle();
    mcp_in_t call = wrapkit_in(NULL, NULL, NULL,
                               "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"sync_now\"}}");
    mcp_in_t list = wrapkit_in(NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    plain.families = NULL;
    plain.n_families = 0;
    wrapkit_fill_view(&bare_view, &plain);
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &call, &used->out), MCPWRAP_FAILED);
    used = wrapkit_fresh_scratch();
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &list, &used->out), MCPWRAP_ANSWERED);
    CHECK_EQ_U64(test, used->out.status.status, 200);
}

static void t_route_fails_when_the_view_is_not_its_own_arrays(ctest_t *test) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, run_call);
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    wrapkit_fill_view(&bare_view, wrapkit_oracle());
    bare_view.server.toolsets = wrapkit_oracle()->toolsets;
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &request, &used->out), MCPWRAP_FAILED);
    wrapkit_fill_view(&bare_view, wrapkit_oracle());
    bare_view.toolsets[1].tools = wrapkit_oracle()->toolsets[1].tools;
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &request, &used->out), MCPWRAP_FAILED);
    wrapkit_fill_view(&bare_view, wrapkit_oracle());
    bare_view.toolsets[2].n_tools = MCPWRAP_TOOLS;
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &request, &used->out), MCPWRAP_FAILED);
    wrapkit_fill_view(&bare_view, wrapkit_oracle());
    bare_view.server.n_toolsets = MCPWRAP_TOOLSETS + 1u;
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &request, &used->out), MCPWRAP_FAILED);
    wrapkit_fill_view(&bare_view, wrapkit_oracle());
    bare_view.server.families = wrapkit_oracle()->families;
    CHECK_EQ_U64(test, mcpwrap_route(&bare_view, &request, &used->out), MCPWRAP_FAILED);
    CHECK_EQ_U64(test, used->out.status.status, 500);
}

static void t_bind_points_every_tool_and_the_admit_hook_at_the_wrapper(ctest_t *test) {
    mcpwrap_bind(NULL);
    memset(&bare_view, 0, sizeof bare_view);
    mcpwrap_bind(&bare_view);
    CHECK(test, bare_view.tools[0].call != NULL);
    for (size_t index = 0; index < MCPWRAP_TOOLS; index++) {
        CHECK(test, bare_view.tools[index].call == bare_view.tools[0].call);
    }
    for (size_t index = 0; index < MCPWRAP_TOOLSETS; index++) {
        CHECK(test, bare_view.toolsets[index].ctx == &bare_view.work);
    }
    CHECK(test, bare_view.server.admit != NULL);
    CHECK(test, bare_view.server.admit_ctx == &bare_view.work);
}

static void t_a_body_too_small_for_the_answer_fails_as_mcp_handle_does(ctest_t *test) {
    mcp_in_t list = wrapkit_in(NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    mcp_in_t call = wrapkit_in(NULL, NULL, NULL, run_call);
    wrapkit_sizes(WRAPKIT_ARENA, WRAPKIT_TEXT, 64);
    CHECK_EQ_U64(test, wrapkit_compare(&list), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_FAILED);
    CHECK(test, !wrapkit_one_pass().returned);
    CHECK_EQ_U64(test, wrapkit_compare(&call), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_FAILED);
    wrapkit_section_sizes();
}

CTEST_SUITE("mcpwrap_route",
            {"a_call_hands_on_toolset_tool_family_action_arguments_and_id",
             t_a_call_hands_on_toolset_tool_family_action_arguments_and_id},
            {"a_call_with_only_an_action_hands_on_an_empty_object", t_a_call_with_only_an_action_hands_on_an_empty_object},
            {"a_request_that_is_not_a_call_leaves_no_call_behind", t_a_request_that_is_not_a_call_leaves_no_call_behind},
            {"a_call_whose_id_text_is_256_bytes_is_routed", t_a_call_whose_id_text_is_256_bytes_is_routed},
            {"a_call_whose_id_text_is_257_bytes_gets_the_bad_id_answer",
             t_a_call_whose_id_text_is_257_bytes_gets_the_bad_id_answer},
            {"a_call_whose_id_text_counts_escapes_is_measured_as_written",
             t_a_call_whose_id_text_counts_escapes_is_measured_as_written},
            {"an_unresolved_call_or_a_ping_with_a_long_id_keeps_todays_answer",
             t_an_unresolved_call_or_a_ping_with_a_long_id_keeps_todays_answer},
            {"the_bad_id_answer_is_mcp_handles_answer_to_an_invalid_request",
             t_the_bad_id_answer_is_mcp_handles_answer_to_an_invalid_request},
            {"the_bad_id_answer_fails_without_room", t_the_bad_id_answer_fails_without_room},
            {"route_fails_on_missing_arguments", t_route_fails_on_missing_arguments},
            {"route_fails_on_buffers_that_are_not_fresh", t_route_fails_on_buffers_that_are_not_fresh},
            {"route_fails_when_the_arguments_or_the_id_do_not_fit", t_route_fails_when_the_arguments_or_the_id_do_not_fit},
            {"a_call_on_a_server_without_families_fails", t_a_call_on_a_server_without_families_fails},
            {"route_fails_when_the_view_is_not_its_own_arrays", t_route_fails_when_the_view_is_not_its_own_arrays},
            {"bind_points_every_tool_and_the_admit_hook_at_the_wrapper",
             t_bind_points_every_tool_and_the_admit_hook_at_the_wrapper},
            {"a_body_too_small_for_the_answer_fails_as_mcp_handle_does",
             t_a_body_too_small_for_the_answer_fails_as_mcp_handle_does})
