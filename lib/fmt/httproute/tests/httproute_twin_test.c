#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

static const char bare_404[] = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char bare_403[] = "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char allow_post_405[] =
    "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static uint16_t decided(const char *raw) {
    routekit_rules rules = routekit_today();
    return routekit_decide(&rules, raw);
}

static bool served_by_the_mcp_row(const char *raw) {
    return decided(raw) == ROUTEKIT_SERVED && routekit_last_row() == 0 && routekit_mcp_table()->rows[0].serve == 1;
}

static void t_post_mcp_is_served_by_the_mcp_row(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_post("")));
}

static void t_post_mcp_with_a_query_string_is_served_by_the_mcp_row(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_request("POST", "/mcp?invented=1", "")));
    CHECK(test, served_by_the_mcp_row(routekit_request("POST", "/mcp?", "")));
}

static void t_the_mcp_protocol_and_method_headers_leave_the_decision_to_mcp(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_post("MCP-Protocol-Version: 2026-07-28\r\nMcp-Method: tools/list\r\n")));
    CHECK(test, served_by_the_mcp_row(routekit_post("MCP-Protocol-Version: 2026-07-28\r\nMcp-Method: tools/call\r\n")));
    CHECK(test, served_by_the_mcp_row(routekit_post("MCP-Protocol-Version: 1999-01-01\r\n")));
}

static void t_the_mcp_name_header_leaves_the_decision_to_mcp(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_post("Mcp-Method: tools/call\r\nMcp-Name: invented_tool\r\n")));
    CHECK(test, served_by_the_mcp_row(routekit_post("Mcp-Method: tools/call\r\nMcp-Name: another_tool\r\n")));
}

static void t_get_on_mcp_is_405_with_allow_post(ctest_t *test) {
    CHECK_EQ_U64(test, decided("GET /mcp HTTP/1.1\r\nHost: localhost\r\nAccept: text/event-stream\r\n\r\n"), 405);
    CHECK_EQ_U64(test, routekit_last_row(), 0);
    CHECK(test, routekit_is(routekit_written(405, routekit_mcp_table()->rows[0].verbs), allow_post_405));
}

static void t_delete_on_mcp_is_405_with_allow_post(ctest_t *test) {
    CHECK_EQ_U64(test, decided("DELETE /mcp HTTP/1.1\r\nHost: localhost\r\nMcp-Session-Id: invented\r\n\r\n"), 405);
    CHECK(test, routekit_is(routekit_written(405, routekit_mcp_table()->rows[0].verbs), allow_post_405));
}

static void t_any_other_method_on_mcp_is_405(ctest_t *test) {
    static const char *const methods[] = {"PUT", "OPTIONS", "HEAD", "PATCH", "TRACE", "post", "Post", "POSTX"};
    for (size_t index = 0; index < sizeof methods / sizeof methods[0]; index++) {
        CHECK_EQ_U64(test, decided(routekit_request(methods[index], "/mcp", "")), 405);
    }
}

static void t_every_other_path_is_404(ctest_t *test) {
    static const char *const paths[] = {"/",
                                        "/mcp/",
                                        "/mcpx",
                                        "/MCP",
                                        "/.well-known/oauth-protected-resource",
                                        "/.well-known/oauth-authorization-server",
                                        "/.well-known/openid-configuration",
                                        "/.well-known/oauth-protected-resource/mcp",
                                        "/mcp/.well-known/openid-configuration",
                                        "/register"};
    for (size_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        CHECK_EQ_U64(test, decided(routekit_request("GET", paths[index], "")), 404);
        CHECK_EQ_U64(test, decided(routekit_request("POST", paths[index], "")), 404);
    }
    CHECK(test, routekit_is(routekit_written(404, 0), bare_404));
}

static void t_a_present_origin_not_in_the_allow_list_is_403(ctest_t *test) {
    CHECK_EQ_U64(test, decided(routekit_post("Origin: https://attacker.example\r\n")), 403);
    CHECK_EQ_U64(test, decided(routekit_post("Origin: \r\n")), 403);
    CHECK_EQ_U64(test, decided(routekit_post("Origin: https://client.example.evil\r\n")), 403);
    CHECK_EQ_U64(test, decided("GET /mcp HTTP/1.1\r\nHost: localhost\r\nOrigin: null\r\n\r\n"), 403);
    CHECK_EQ_U64(test, decided("GET /nowhere HTTP/1.1\r\nHost: localhost\r\nOrigin: null\r\n\r\n"), 403);
    CHECK(test, routekit_is(routekit_written(403, 0), bare_403));
}

static void t_an_origin_in_the_allow_list_is_allowed(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_post("Origin: https://client.example\r\n")));
    CHECK(test, served_by_the_mcp_row(routekit_post("Origin: https://other.example\r\n")));
}

static void t_an_absent_origin_is_allowed(ctest_t *test) {
    routekit_rules none = {NULL, 0, routekit_mcp_table()};
    CHECK_EQ_U64(test, routekit_decide(&none, routekit_post("")), ROUTEKIT_SERVED);
    CHECK_EQ_U64(test, routekit_decide(&none, routekit_post("Origin: https://client.example\r\n")), 403);
}

static void t_a_request_that_gets_a_json_body_is_served_not_answered_bare(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_post("Accept: application/json, text/event-stream\r\n")));
}

static void t_a_202_has_no_body(ctest_t *test) {
    CHECK(test, routekit_is(routekit_written(202, 0), "HTTP/1.1 202 Accepted\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_parser_errors_map_through_httpsrv_status_of(ctest_t *test) {
    static const httpsrv_rc_t codes[] = {HTTPSRV_BAD_REQUEST, HTTPSRV_LENGTH_REQUIRED, HTTPSRV_BODY_TOO_LARGE,
                                         HTTPSRV_HEAD_TOO_LARGE, HTTPSRV_NOT_IMPLEMENTED, HTTPSRV_VERSION};
    static const char *const want[] = {
        "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 411 Length Required\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 413 Content Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 431 Request Header Fields Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 501 Not Implemented\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 505 HTTP Version Not Supported\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK(test, routekit_is(routekit_written(httpsrv_status_of(codes[index]), 0), want[index]));
    }
    CHECK(test, routekit_written(httpsrv_status_of(HTTPSRV_NEED_MORE), 0).ptr == NULL);
    CHECK(test, routekit_written(httpsrv_status_of(HTTPSRV_DONE), 0).ptr == NULL);
}

static void t_a_failed_answer_is_500_without_body(ctest_t *test) {
    CHECK(test, routekit_is(routekit_written(500, 0),
                            "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_missing_arguments_refuse(ctest_t *test) {
    uint16_t row = 7;
    CHECK(test, !httproute_origin(NULL, 1, core_str_from_cstr("https://client.example")));
    CHECK(test, !httproute_origin(NULL, 1, (core_str_t){NULL, 0}));
    CHECK_EQ_I64(test, httproute_match(NULL, core_str_from_cstr("/mcp"), HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, row, UINT16_MAX);
    CHECK(test, !httproute_write_bare(404, 0, NULL));
}

static void t_a_written_answer_closes_the_connection(ctest_t *test) {
    CHECK(test, routekit_is(routekit_written(405, ROUTEKIT_POST_ONLY), allow_post_405));
    CHECK(test, routekit_is(routekit_written(404, 0), bare_404));
}

static void t_a_request_answered_with_a_body_is_served(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_request("POST", "/mcp", "MCP-Protocol-Version: 2025-11-25\r\n")));
}

static void t_initialize_and_tools_list_requests_are_served(ctest_t *test) {
    CHECK(test, served_by_the_mcp_row(routekit_post("")));
    CHECK(test, served_by_the_mcp_row(routekit_post("MCP-Protocol-Version: 2025-11-25\r\n")));
}

CTEST_SUITE("httproute_twin",
            {"post_mcp_is_served_by_the_mcp_row", t_post_mcp_is_served_by_the_mcp_row},
            {"post_mcp_with_a_query_string_is_served_by_the_mcp_row", t_post_mcp_with_a_query_string_is_served_by_the_mcp_row},
            {"the_mcp_protocol_and_method_headers_leave_the_decision_to_mcp",
             t_the_mcp_protocol_and_method_headers_leave_the_decision_to_mcp},
            {"the_mcp_name_header_leaves_the_decision_to_mcp", t_the_mcp_name_header_leaves_the_decision_to_mcp},
            {"get_on_mcp_is_405_with_allow_post", t_get_on_mcp_is_405_with_allow_post},
            {"delete_on_mcp_is_405_with_allow_post", t_delete_on_mcp_is_405_with_allow_post},
            {"any_other_method_on_mcp_is_405", t_any_other_method_on_mcp_is_405},
            {"every_other_path_is_404", t_every_other_path_is_404},
            {"a_present_origin_not_in_the_allow_list_is_403", t_a_present_origin_not_in_the_allow_list_is_403},
            {"an_origin_in_the_allow_list_is_allowed", t_an_origin_in_the_allow_list_is_allowed},
            {"an_absent_origin_is_allowed", t_an_absent_origin_is_allowed},
            {"a_request_that_gets_a_json_body_is_served_not_answered_bare",
             t_a_request_that_gets_a_json_body_is_served_not_answered_bare},
            {"a_202_has_no_body", t_a_202_has_no_body},
            {"parser_errors_map_through_httpsrv_status_of", t_parser_errors_map_through_httpsrv_status_of},
            {"a_failed_answer_is_500_without_body", t_a_failed_answer_is_500_without_body},
            {"missing_arguments_refuse", t_missing_arguments_refuse},
            {"a_written_answer_closes_the_connection", t_a_written_answer_closes_the_connection},
            {"a_request_answered_with_a_body_is_served", t_a_request_answered_with_a_body_is_served},
            {"initialize_and_tools_list_requests_are_served", t_initialize_and_tools_list_requests_are_served})
