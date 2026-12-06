#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

typedef struct twin_case {
    const char *version;
    const char *method;
    const char *name;
    const char *body;
    mcpwrap_rc route;
} twin_case;

static const char modern[] = "2026-07-28";

static const twin_case handshake_cases[] = {
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-06-18\","
     "\"capabilities\":{},\"clientInfo\":{\"name\":\"invented\",\"version\":\"1\"}}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":\"i\",\"method\":\"initialize\",\"params\":[\"2025-06-18\"]}",
     MCPWRAP_ANSWERED},
    {modern, "initialize", NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2026-07-28\"}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}", MCPWRAP_ANSWERED},
    {"2025-06-18", NULL, NULL, "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/cancelled\",\"params\":{\"requestId\":3}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {"2025-11-25", NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":\"ping-1\",\"method\":\"ping\",\"params\":{}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}", MCPWRAP_ANSWERED},
    {"2025-03-26", NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"does/not_exist\",\"params\":{}}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"server/discover\"}", MCPWRAP_ANSWERED},
};

static const twin_case call_cases[] = {
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
     "{\"action\":\"add\",\"name\":\"Ana Example\",\"email\":\"ana@example.com\"}}}",
     MCPWRAP_CALL},
    {"2025-06-18", NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":\"c-1\",\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":"
     "{\"action\":\"find\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":"
     "{\"date\":\"2031-01-02\",\"action\":\"find\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
     "{\"action\":\"remove\",\"person\":2}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":"
     "{\"action\":\"flood\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
     "{\"action\":\"rename\",\"break\":true}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
     "{\"action\":\"rename\",\"garble\":true}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":"
     "{\"action\":\"status\",\"size\":40,\"fill\":\"\\n\\\"\",\"error\":true}}}",
     MCPWRAP_CALL},
    {"2025-11-25", NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"_meta\":{\"progressToken\":1},"
     "\"arguments\":{\"action\":\"run\",\"system\":\"pos\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"params\":{\"arguments\":{\"action\":\"upcoming\"},\"name\":\"calendar\"},\"method\":\"tools/call\",\"id\":-12,"
     "\"jsonrpc\":\"2.0\"}",
     MCPWRAP_CALL},
};

static const twin_case refused_call_cases[] = {
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"nothing\"}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"add_person\",\"arguments\":{}}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{}}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\"}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
     "{\"action\":\"fly\"}}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
     "{\"action\":7}}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":[1]}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":null}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":7}}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":[\"people\"]}",
     MCPWRAP_ANSWERED},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":\"add\"}}}",
     MCPWRAP_ANSWERED},
};

static const twin_case malformed_cases[] = {
    {NULL, NULL, NULL, "{\"jsonrpc\":", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "\xef\xbb\xbf{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"p\xffng\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1,\"id\":2,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1.5,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":null,\"method\":\"tools/call\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":[1],\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":true,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1e2,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":9223372036854775808,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"1.0\",\"id\":9,\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"id\":\"x\",\"method\":\"ping\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"method\":7}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"method\":\"ping\",\"params\":\"x\"}", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "[{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}]", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "[]", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "7", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "\"ping\"", MCPWRAP_ANSWERED},
    {NULL, NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"} x", MCPWRAP_ANSWERED},
};

static const twin_case id_cases[] = {
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":0,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":-0,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":9223372036854775807,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\","
     "\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":-9223372036854775808,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\","
     "\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":\"\",\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":\"a\\u0041\\/\\n\\u00e9\\ud83d\\ude00\\\"\\\\\\u0000\",\"method\":\"tools/call\","
     "\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":\"\xe6\x97\xa5\xe6\x9c\xac\",\"method\":\"tools/call\",\"params\":{\"name\":\"sync\","
     "\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_CALL},
    {NULL, NULL, NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":null,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":\"run\"}}}",
     MCPWRAP_ANSWERED},
};

static const twin_case modern_cases[] = {
    {modern, "tools/list", NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{\"_meta\":{\"io.modelcontextprotocol/"
     "protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {modern, "server/discover", NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":\"d\",\"method\":\"server/discover\",\"params\":{\"_meta\":{\"io.modelcontextprotocol/"
     "protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {modern, "ping", NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"ping\",\"params\":{\"_meta\":{\"io.modelcontextprotocol/"
     "protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {modern, "tools/call", "people",
     "{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\",\"name\":\"Bo\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
     "\"io.modelcontextprotocol/clientCapabilities\":{\"elicitation\":{}}}}}",
     MCPWRAP_CALL},
    {modern, "tools/call", "=?base64?cGVvcGxl?=",
     "{\"jsonrpc\":\"2.0\",\"id\":\"m\",\"method\":\"tools/call\",\"params\":{\"_meta\":{\"io.modelcontextprotocol/"
     "protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}},\"name\":\"people\","
     "\"arguments\":{\"action\":\"remove\",\"person\":1}}}",
     MCPWRAP_CALL},
    {modern, "tools/call", "calendar",
     "{\"jsonrpc\":\"2.0\",\"id\":12,\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":{\"action\":"
     "\"find\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
     "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_CALL},
    {modern, "tools/call", "sync",
     "{\"jsonrpc\":\"2.0\",\"id\":13,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{\"action\":"
     "\"flood\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
     "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_CALL},
    {modern, "tools/call", "calendar",
     "{\"jsonrpc\":\"2.0\",\"id\":14,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
     "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {modern, "tools/call", NULL,
     "{\"jsonrpc\":\"2.0\",\"id\":15,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
     "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {modern, "tools/call", "people",
     "{\"jsonrpc\":\"2.0\",\"id\":16,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\"}}}",
     MCPWRAP_ANSWERED},
    {modern, "tools/call", "people",
     "{\"jsonrpc\":\"2.0\",\"id\":17,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2025-06-18\","
     "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {"2025-06-18", "tools/call", "people",
     "{\"jsonrpc\":\"2.0\",\"id\":18,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2025-06-18\","
     "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
     MCPWRAP_ANSWERED},
    {"1999-01-01", NULL, NULL, "{\"jsonrpc\":\"2.0\",\"id\":19,\"method\":\"tools/list\"}", MCPWRAP_ANSWERED},
    {"", "tools/call", "people",
     "{\"jsonrpc\":\"2.0\",\"id\":20,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":"
     "\"add\"}}}",
     MCPWRAP_ANSWERED},
};

static void check_cases(ctest_t *test, const twin_case *cases, size_t count) {
    wrapkit_section_sizes();
    for (size_t index = 0; index < count; index++) {
        mcp_in_t request = wrapkit_in(cases[index].version, cases[index].method, cases[index].name, cases[index].body);
        wrapkit_verdict verdict = wrapkit_compare(&request);
        CHECK_EQ_U64(test, index * 10u + verdict, index * 10u + WRAPKIT_SAME);
        CHECK_EQ_U64(test, index * 10u + wrapkit_routed(), index * 10u + cases[index].route);
        CHECK(test, wrapkit_one_pass().returned);
    }
}

static void t_handshakes_lists_pings_and_other_methods_are_answered_by_route(ctest_t *test) {
    check_cases(test, handshake_cases, sizeof handshake_cases / sizeof handshake_cases[0]);
}

static void t_resolved_calls_are_routed_and_answered_with_todays_bytes(ctest_t *test) {
    check_cases(test, call_cases, sizeof call_cases / sizeof call_cases[0]);
}

static void t_calls_refused_before_any_tool_runs_are_answered_by_route(ctest_t *test) {
    check_cases(test, refused_call_cases, sizeof refused_call_cases / sizeof refused_call_cases[0]);
}

static void t_every_malformed_request_is_answered_by_route_as_today(ctest_t *test) {
    check_cases(test, malformed_cases, sizeof malformed_cases / sizeof malformed_cases[0]);
}

static void t_ids_of_every_kind_come_back_as_today(ctest_t *test) {
    check_cases(test, id_cases, sizeof id_cases / sizeof id_cases[0]);
}

static void t_modern_requests_route_and_answer_as_today(ctest_t *test) {
    check_cases(test, modern_cases, sizeof modern_cases / sizeof modern_cases[0]);
}

static void t_a_resolved_call_answers_status_and_body_from_the_reply(ctest_t *test) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, call_cases[0].body);
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
    CHECK(test, wrapkit_body_is(wrapkit_two_pass(),
                                "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
                                "\"people:{\\\"name\\\":\\\"Ana Example\\\",\\\"email\\\":\\\"ana@example.com\\\"}\"}],"
                                "\"isError\":false}}"));
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 200);
}

CTEST_SUITE("mcpwrap_twin", {"handshakes_lists_pings_and_other_methods_are_answered_by_route",
                             t_handshakes_lists_pings_and_other_methods_are_answered_by_route},
            {"resolved_calls_are_routed_and_answered_with_todays_bytes",
             t_resolved_calls_are_routed_and_answered_with_todays_bytes},
            {"calls_refused_before_any_tool_runs_are_answered_by_route",
             t_calls_refused_before_any_tool_runs_are_answered_by_route},
            {"every_malformed_request_is_answered_by_route_as_today", t_every_malformed_request_is_answered_by_route_as_today},
            {"ids_of_every_kind_come_back_as_today", t_ids_of_every_kind_come_back_as_today},
            {"modern_requests_route_and_answer_as_today", t_modern_requests_route_and_answer_as_today},
            {"a_resolved_call_answers_status_and_body_from_the_reply", t_a_resolved_call_answers_status_and_body_from_the_reply})
