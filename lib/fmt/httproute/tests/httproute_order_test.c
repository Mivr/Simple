#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

enum { EVERY_BIT = 0xFF };

static const httproute_row any_rows[] = {{{"/any", 4}, EVERY_BIT, 1, {0}}};
static const httproute_table any_table = {any_rows, 1, {0}};

static uint8_t frame_code(const char *method) {
    return httproute_verb_of(routekit_frame_method(routekit_request(method, "/mcp?q=1", "")));
}

static void t_the_method_code_is_read_from_the_frame_up_to_the_target(ctest_t *test) {
    static const char *const named[] = {"POST", "GET", "HEAD", "PUT", "DELETE", "OPTIONS", "PATCH"};
    for (size_t index = 0; index < sizeof named / sizeof named[0]; index++) {
        CHECK(test, routekit_is(routekit_frame_method(routekit_request(named[index], "/mcp", "")), named[index]));
        CHECK_EQ_U64(test, frame_code(named[index]), HTTPROUTE_POST + index);
    }
}

static void t_a_method_outside_the_seven_is_code_eight_from_the_frame(ctest_t *test) {
    static const char *const others[] = {"TRACE", "CONNECT", "M-SEARCH", "post", "Post", "POSTX", "PROPFIND", "!"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, routekit_is(routekit_frame_method(routekit_request(others[index], "/mcp", "")), others[index]));
        CHECK_EQ_U64(test, frame_code(others[index]), HTTPROUTE_OTHER);
    }
}

static void t_a_frame_that_does_not_parse_gives_no_method(ctest_t *test) {
    CHECK(test, routekit_frame_method(" POST /mcp HTTP/1.1\r\nHost: localhost\r\n\r\n").ptr == NULL);
    CHECK(test, routekit_frame_method("POST  /mcp HTTP/1.1\r\nHost: localhost\r\n\r\n").ptr == NULL);
}

static void t_code_eight_on_a_known_path_is_405_and_never_listed(ctest_t *test) {
    routekit_rules every = {NULL, 0, &any_table};
    uint16_t row = 9;
    CHECK_EQ_U64(test, routekit_decide(&every, routekit_request("TRACE", "/any", "")), 405);
    CHECK_EQ_I64(test, httproute_match(&any_table, core_str_from_cstr("/any"), HTTPROUTE_OTHER, &row), HTTPROUTE_NO_VERB);
    CHECK_EQ_U64(test, row, 0);
    CHECK(test, routekit_is(routekit_written(405, EVERY_BIT),
                            "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST, GET, HEAD, PUT, DELETE, OPTIONS, PATCH\r\n"
                            "Content-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_code_eight_on_an_unknown_path_is_404(ctest_t *test) {
    routekit_rules every = {NULL, 0, &any_table};
    CHECK_EQ_U64(test, routekit_decide(&every, routekit_request("TRACE", "/other", "")), 404);
}

static void t_the_origin_is_decided_before_the_path_and_the_method(ctest_t *test) {
    routekit_rules today = routekit_today();
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("POST", "/mcp", "Origin: https://attacker.example\r\n")), 403);
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("GET", "/mcp", "Origin: https://attacker.example\r\n")), 403);
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("GET", "/none", "Origin: https://attacker.example\r\n")), 403);
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("TRACE", "/none", "Origin: https://attacker.example\r\n")), 403);
}

static void t_the_path_is_decided_before_the_method(ctest_t *test) {
    routekit_rules today = routekit_today();
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("GET", "/none", "Origin: https://client.example\r\n")), 404);
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("GET", "/mcp", "Origin: https://client.example\r\n")), 405);
    CHECK_EQ_U64(test, routekit_decide(&today, routekit_request("POST", "/mcp", "Origin: https://client.example\r\n")), ROUTEKIT_SERVED);
}

CTEST_SUITE("httproute_order",
            {"the_method_code_is_read_from_the_frame_up_to_the_target", t_the_method_code_is_read_from_the_frame_up_to_the_target},
            {"a_method_outside_the_seven_is_code_eight_from_the_frame", t_a_method_outside_the_seven_is_code_eight_from_the_frame},
            {"a_frame_that_does_not_parse_gives_no_method", t_a_frame_that_does_not_parse_gives_no_method},
            {"code_eight_on_a_known_path_is_405_and_never_listed", t_code_eight_on_a_known_path_is_405_and_never_listed},
            {"code_eight_on_an_unknown_path_is_404", t_code_eight_on_an_unknown_path_is_404},
            {"the_origin_is_decided_before_the_path_and_the_method", t_the_origin_is_decided_before_the_path_and_the_method},
            {"the_path_is_decided_before_the_method", t_the_path_is_decided_before_the_method})
