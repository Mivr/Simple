#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { WIDE_ARENA = 65536, TEXT_MOST = WRAPKIT_TEXT - 1, SWEEP_TOP = 12288, SWEEP_STEP = 8, LIST_SWEEP_STEP = 64 };

static char body_storage[WRAPKIT_REQUEST_MAX + 1];

static const char call_head[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":{";
static const char call_tail[] = "\"date\":\"2031-01-02\",\"action\":\"find\"}}}";

static mcp_in_t largest_with(const char *open, char fill, const char *close) {
    size_t used = strlen(call_head) + strlen(open) + strlen(close) + strlen(call_tail);
    size_t filled = WRAPKIT_REQUEST_MAX - used;
    memset(body_storage, 0, sizeof body_storage);
    strcpy(body_storage, call_head);
    strcat(body_storage, open);
    memset(body_storage + strlen(body_storage), fill, filled);
    strcat(body_storage, close);
    strcat(body_storage, call_tail);
    return wrapkit_in(NULL, NULL, NULL, body_storage);
}

static mcp_in_t largest_value_list(void) {
    core_buf_t body;
    size_t fixed = strlen(call_head) + strlen("\"v\":[") + strlen("0],") + strlen(call_tail);
    size_t pairs = (WRAPKIT_REQUEST_MAX - fixed) / 2u;
    if (!core_buf_init(&body, body_storage, sizeof body_storage)) {
        return wrapkit_in(NULL, NULL, NULL, "");
    }
    core_buf_put_str(&body, core_str_from_cstr(call_head));
    core_buf_put_str(&body, core_str_from_cstr("\"v\":["));
    for (size_t index = 0; index < pairs; index++) {
        core_buf_put_str(&body, core_str_from_cstr("0,"));
    }
    core_buf_put_str(&body, core_str_from_cstr((WRAPKIT_REQUEST_MAX - fixed) % 2u == 1u ? " 0]," : "0],"));
    core_buf_put_str(&body, core_str_from_cstr(call_tail));
    return wrapkit_in(NULL, NULL, NULL, body_storage);
}

static mcp_in_t status_call(const char *identity, size_t size, const char *fill) {
    static char storage[1024];
    core_buf_t body;
    if (!core_buf_init(&body, storage, sizeof storage)) {
        return wrapkit_in(NULL, NULL, NULL, "");
    }
    core_buf_put_str(&body, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":"));
    core_buf_put_str(&body, core_str_from_cstr(identity));
    core_buf_put_str(&body, core_str_from_cstr(",\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":"
                                               "{\"action\":\"status\",\"size\":"));
    core_buf_put_u64(&body, size);
    core_buf_put_str(&body, core_str_from_cstr(",\"fill\":"));
    core_buf_put_str(&body, core_str_from_cstr(fill));
    core_buf_put_str(&body, core_str_from_cstr("}}}"));
    return wrapkit_in(NULL, NULL, NULL, storage);
}

static void t_the_largest_request_of_one_long_argument_is_answered_alike(ctest_t *test) {
    mcp_in_t request = largest_with("\"note\":\"", 'a', "\",");
    wrapkit_scratch *used = NULL;
    CHECK_EQ_U64(test, request.body.len, WRAPKIT_REQUEST_MAX);
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_CALL);
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 200);
    used = wrapkit_fresh_scratch();
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, &used->out), MCPWRAP_CALL);
    CHECK_EQ_U64(test, core_buf_len(&used->args), WRAPKIT_REQUEST_MAX - strlen(call_head) - strlen(call_tail) + 1u + 20u);
}

static void t_the_largest_request_of_small_values_exceeds_the_arena_alike(ctest_t *test) {
    mcp_in_t request = largest_value_list();
    CHECK_EQ_U64(test, request.body.len, WRAPKIT_REQUEST_MAX);
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_ANSWERED);
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 500);
    CHECK(test, wrapkit_body_is(wrapkit_two_pass(),
                                "{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32603,\"message\":\"Internal error\"}}"));
}

static void t_the_largest_printable_answer_and_longest_id_fit_the_section_body(ctest_t *test) {
    char identity[MCPWRAP_ID_MAX + 1];
    memset(identity, 'i', MCPWRAP_ID_MAX);
    identity[0] = '"';
    identity[MCPWRAP_ID_MAX - 1] = '"';
    identity[MCPWRAP_ID_MAX] = '\0';
    mcp_in_t request = status_call(identity, TEXT_MOST, "\"a\"");
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_CALL);
    CHECK(test, wrapkit_two_pass().returned);
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 200);
    CHECK(test, wrapkit_two_pass().body.len > TEXT_MOST + MCPWRAP_ID_MAX);
}

static void t_the_largest_answer_of_control_bytes_fits_the_section_body(ctest_t *test) {
    mcp_in_t request = status_call("1", TEXT_MOST, "\"\\n\"");
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_CALL);
    CHECK(test, wrapkit_two_pass().returned);
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 200);
    CHECK(test, wrapkit_two_pass().body.len > 6u * TEXT_MOST);
}

static mcp_tool_t wide_tool;
static mcp_toolset_t wide_toolset;
static mcp_server_t wide_server;
static mcpwrap_server wide_view;
static char wide_description[WRAPKIT_BODY];
static _Alignas(64) unsigned char one_arena_memory[WIDE_ARENA];
static char one_text_memory[WRAPKIT_TEXT];
static char one_body_memory[WRAPKIT_BODY];
static char answer_memory[WRAPKIT_ANSWER + 1];

static const mcp_server_t *wide_server_of(size_t description) {
    memset(wide_description, 'd', sizeof wide_description);
    wide_tool = (mcp_tool_t){core_str_from_cstr("wide_tool"), core_str_from_cstr(""),
                             (core_str_t){wide_description, description}, core_str_from_cstr("{\"type\":\"object\"}"), NULL,
                             MCP_TOOL_READ_ONLY};
    wide_toolset = (mcp_toolset_t){&wide_tool, 1, NULL};
    wide_server = (mcp_server_t){core_str_from_cstr("wide"), core_str_from_cstr("1"), core_str_from_cstr(""),
                                 &wide_toolset, 1, NULL, NULL, NULL, 0};
    wrapkit_fill_view(&wide_view, &wide_server);
    return &wide_server;
}

static bool one_pass_list(const mcp_server_t *server, const mcp_in_t *request, core_buf_t *body, mcp_out_t *status) {
    core_arena_t arena;
    core_buf_t text;
    if (!core_arena_init(&arena, one_arena_memory, sizeof one_arena_memory) ||
        !core_buf_init(&text, one_text_memory, sizeof one_text_memory) ||
        !core_buf_init(body, one_body_memory, sizeof one_body_memory)) {
        return false;
    }
    return mcp_handle(server, request, &arena, &text, body, status);
}

static size_t wide_list_length(size_t description) {
    mcp_in_t list = wrapkit_in(NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    core_buf_t body;
    mcp_out_t status = {0, false};
    if (!one_pass_list(wide_server_of(description), &list, &body, &status)) {
        return 0;
    }
    return core_buf_len(&body);
}

static mcpwrap_rc wide_route(size_t description, mcp_out_t *one_status, bool *same) {
    mcp_in_t list = wrapkit_in(NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    core_buf_t body;
    bool returned = one_pass_list(wide_server_of(description), &list, &body, one_status);
    wrapkit_scratch *used = NULL;
    mcpwrap_rc routed = MCPWRAP_FAILED;
    wrapkit_section_sizes();
    used = wrapkit_fresh_scratch();
    routed = mcpwrap_route(&wide_view, &list, &used->out);
    *same = returned == (routed == MCPWRAP_ANSWERED) && core_str_eq(core_buf_str(&body), core_buf_str(&used->body)) &&
            one_status->status == used->out.status.status && one_status->has_body == used->out.status.has_body;
    return routed;
}

static void t_a_body_at_the_limit_is_answered_and_one_past_it_fails_alike(ctest_t *test) {
    size_t base = wide_list_length(1) - 1u;
    size_t fitting = WRAPKIT_BODY - 1u - base;
    mcp_out_t status = {0, false};
    bool same = false;
    CHECK(test, base > 1);
    CHECK_EQ_U64(test, wide_list_length(fitting), WRAPKIT_BODY - 1u);
    CHECK_EQ_U64(test, wide_route(fitting, &status, &same), MCPWRAP_ANSWERED);
    CHECK(test, same);
    CHECK_EQ_U64(test, status.status, 200);
    CHECK_EQ_U64(test, wide_route(fitting + 1u, &status, &same), MCPWRAP_FAILED);
    CHECK(test, same);
    CHECK_EQ_U64(test, status.status, 500);
    CHECK(test, !status.has_body);
}

static void t_the_largest_body_and_its_head_fit_the_answer_buffer(ctest_t *test) {
    size_t fitting = WRAPKIT_BODY - wide_list_length(1);
    mcp_out_t status = {0, false};
    bool same = false;
    core_buf_t answer;
    CHECK_EQ_U64(test, wide_route(fitting, &status, &same), MCPWRAP_ANSWERED);
    CHECK(test, core_buf_init(&answer, answer_memory, WRAPKIT_ANSWER));
    CHECK(test, httproute_write_json(200, (core_str_t){one_body_memory, WRAPKIT_BODY - 1u}, &answer));
    CHECK(test, core_buf_len(&answer) - (WRAPKIT_BODY - 1u) <= WRAPKIT_ANSWER - WRAPKIT_BODY);
    size_t length = core_buf_len(&answer);
    CHECK(test, core_buf_init(&answer, answer_memory, length + 1u));
    CHECK(test, httproute_write_json(200, (core_str_t){one_body_memory, WRAPKIT_BODY - 1u}, &answer));
    CHECK(test, core_buf_init(&answer, answer_memory, length));
    CHECK(test, !httproute_write_json(200, (core_str_t){one_body_memory, WRAPKIT_BODY - 1u}, &answer));
}

static void sweep(ctest_t *test, const mcp_in_t *request, size_t step) {
    size_t different = 0;
    size_t first = SIZE_MAX;
    for (size_t arena = 0; arena <= SWEEP_TOP; arena += step) {
        wrapkit_sizes(arena, WRAPKIT_TEXT, WRAPKIT_BODY);
        if (wrapkit_compare(request) != WRAPKIT_SAME) {
            different++;
            first = first == SIZE_MAX ? arena : first;
        }
    }
    CHECK_EQ_U64(test, different, 0);
    CHECK_EQ_U64(test, first, SIZE_MAX);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_CALL);
    wrapkit_section_sizes();
}

static void t_every_arena_size_answers_a_call_alike_in_both_passes(ctest_t *test) {
    mcp_in_t legacy = wrapkit_in("2025-06-18", NULL, NULL,
                                 "{\"jsonrpc\":\"2.0\",\"id\":\"s-1\",\"method\":\"tools/call\",\"params\":{\"name\":\"people\","
                                 "\"arguments\":{\"action\":\"rename\",\"person\":3,\"name\":\"Bo\"}}}");
    mcp_in_t modern = wrapkit_in("2026-07-28", "tools/call", "people",
                                 "{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"tools/call\",\"params\":{\"name\":\"people\","
                                 "\"arguments\":{\"action\":\"add\",\"name\":\"Bo\"},\"_meta\":{\"io.modelcontextprotocol/"
                                 "protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}");
    sweep(test, &legacy, SWEEP_STEP);
    sweep(test, &modern, SWEEP_STEP);
}

static void t_every_arena_size_answers_a_list_alike_in_both_passes(ctest_t *test) {
    mcp_in_t list = wrapkit_in(NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    size_t different = 0;
    for (size_t arena = 0; arena <= SWEEP_TOP * 4u; arena += LIST_SWEEP_STEP) {
        wrapkit_sizes(arena, WRAPKIT_TEXT, WRAPKIT_BODY);
        different += wrapkit_compare(&list) == WRAPKIT_SAME ? 0u : 1u;
    }
    CHECK_EQ_U64(test, different, 0);
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 200);
    wrapkit_section_sizes();
}

CTEST_SUITE("mcpwrap_sizes",
            {"the_largest_request_of_one_long_argument_is_answered_alike",
             t_the_largest_request_of_one_long_argument_is_answered_alike},
            {"the_largest_request_of_small_values_exceeds_the_arena_alike",
             t_the_largest_request_of_small_values_exceeds_the_arena_alike},
            {"the_largest_printable_answer_and_longest_id_fit_the_section_body",
             t_the_largest_printable_answer_and_longest_id_fit_the_section_body},
            {"the_largest_answer_of_control_bytes_fits_the_section_body",
             t_the_largest_answer_of_control_bytes_fits_the_section_body},
            {"a_body_at_the_limit_is_answered_and_one_past_it_fails_alike",
             t_a_body_at_the_limit_is_answered_and_one_past_it_fails_alike},
            {"the_largest_body_and_its_head_fit_the_answer_buffer", t_the_largest_body_and_its_head_fit_the_answer_buffer},
            {"every_arena_size_answers_a_call_alike_in_both_passes", t_every_arena_size_answers_a_call_alike_in_both_passes},
            {"every_arena_size_answers_a_list_alike_in_both_passes", t_every_arena_size_answers_a_list_alike_in_both_passes})
