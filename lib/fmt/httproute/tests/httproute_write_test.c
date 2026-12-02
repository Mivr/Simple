#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

enum { ROOM = 256, EVERY_NAMED = 0x7F, OTHER_BIT = 1 << (HTTPROUTE_OTHER - 1) };

static const char head_405[] = "HTTP/1.1 405 Method Not Allowed\r\n";
static const char tail_bare[] = "Content-Length: 0\r\nConnection: close\r\n\r\n";
static const char bare_404[] = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static char room[ROOM];

static bool is_405_allowing(uint8_t verbs, const char *names) {
    char want[ROOM];
    size_t used = 0;
    memcpy(want, head_405, sizeof head_405 - 1u);
    used = sizeof head_405 - 1u;
    memcpy(want + used, "Allow: ", 7);
    used += 7;
    memcpy(want + used, names, strlen(names));
    used += strlen(names);
    memcpy(want + used, "\r\n", 2);
    used += 2;
    memcpy(want + used, tail_bare, sizeof tail_bare);
    return routekit_is(routekit_written(405, verbs), want);
}

static void t_every_status_today_writes_bare(ctest_t *test) {
    static const uint16_t statuses[] = {202, 400, 403, 404, 411, 413, 431, 500, 501, 503, 505};
    static const char *const lines[] = {"202 Accepted",        "400 Bad Request",           "403 Forbidden",
                                        "404 Not Found",       "411 Length Required",       "413 Content Too Large",
                                        "431 Request Header Fields Too Large", "500 Internal Server Error",
                                        "501 Not Implemented", "503 Service Unavailable",   "505 HTTP Version Not Supported"};
    char want[ROOM];
    for (size_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        size_t line = strlen(lines[index]);
        memcpy(want, "HTTP/1.1 ", 9);
        memcpy(want + 9, lines[index], line);
        memcpy(want + 9 + line, "\r\n", 2);
        memcpy(want + 11 + line, tail_bare, sizeof tail_bare);
        CHECK(test, routekit_is(routekit_written(statuses[index], 0), want));
    }
}

static void t_allow_lists_the_row_methods_in_code_order(ctest_t *test) {
    CHECK(test, is_405_allowing(0x01, "POST"));
    CHECK(test, is_405_allowing(0x02, "GET"));
    CHECK(test, is_405_allowing(0x03, "POST, GET"));
    CHECK(test, is_405_allowing(0x1A, "GET, PUT, DELETE"));
    CHECK(test, is_405_allowing(0x60, "OPTIONS, PATCH"));
    CHECK(test, is_405_allowing(EVERY_NAMED, "POST, GET, HEAD, PUT, DELETE, OPTIONS, PATCH"));
}

static void t_the_other_bit_names_no_method(ctest_t *test) {
    CHECK(test, is_405_allowing(EVERY_NAMED | OTHER_BIT, "POST, GET, HEAD, PUT, DELETE, OPTIONS, PATCH"));
    CHECK(test, is_405_allowing(0x01 | OTHER_BIT, "POST"));
    CHECK(test, routekit_is(routekit_written(405, OTHER_BIT),
                            "HTTP/1.1 405 Method Not Allowed\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_no_methods_write_no_allow_header(ctest_t *test) {
    CHECK(test, routekit_is(routekit_written(405, 0),
                            "HTTP/1.1 405 Method Not Allowed\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
    CHECK(test, routekit_is(routekit_written(404, 0), bare_404));
}

static void t_allow_is_written_with_any_status_given_methods(ctest_t *test) {
    CHECK(test, routekit_is(routekit_written(200, 0x01), "HTTP/1.1 200 OK\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_a_status_the_writer_cannot_express_writes_nothing(ctest_t *test) {
    static const uint16_t refused[] = {0, 100, 199, 204, 304, 600, 999, 65535};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, routekit_written(refused[index], 0).ptr == NULL);
        CHECK(test, routekit_written(refused[index], 0x01).ptr == NULL);
    }
}

static void t_a_status_without_a_reason_has_an_empty_reason(ctest_t *test) {
    CHECK(test, routekit_is(routekit_written(299, 0), "HTTP/1.1 299 \r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_the_answer_is_appended(ctest_t *test) {
    core_buf_t answer;
    CHECK(test, core_buf_init(&answer, room, sizeof room));
    core_buf_put_str(&answer, core_str_from_cstr("before|"));
    CHECK(test, httproute_write_bare(404, 0, &answer));
    CHECK(test, core_str_starts_with(core_buf_str(&answer), core_str_from_cstr("before|HTTP/1.1 404 ")));
    CHECK_EQ_U64(test, core_buf_len(&answer), 7 + strlen(bare_404));
}

static void t_an_answer_that_does_not_fit_leaves_the_buffer_as_it_was(ctest_t *test) {
    core_buf_t answer;
    size_t need = strlen(bare_404);
    CHECK(test, core_buf_init(&answer, room, need));
    CHECK(test, !httproute_write_bare(404, 0, &answer));
    CHECK_EQ_U64(test, core_buf_len(&answer), 0);
    CHECK(test, core_buf_init(&answer, room, need + 1u));
    CHECK(test, httproute_write_bare(404, 0, &answer));
    CHECK(test, routekit_is(core_buf_str(&answer), bare_404));
}

static void t_a_full_buffer_takes_nothing_more(ctest_t *test) {
    core_buf_t answer;
    CHECK(test, core_buf_init(&answer, room, 4));
    core_buf_put_str(&answer, core_str_from_cstr("12345"));
    CHECK(test, !httproute_write_bare(404, 0, &answer));
    CHECK_EQ_U64(test, core_buf_len(&answer), 0);
}

CTEST_SUITE("httproute_write",
            {"every_status_today_writes_bare", t_every_status_today_writes_bare},
            {"allow_lists_the_row_methods_in_code_order", t_allow_lists_the_row_methods_in_code_order},
            {"the_other_bit_names_no_method", t_the_other_bit_names_no_method},
            {"no_methods_write_no_allow_header", t_no_methods_write_no_allow_header},
            {"allow_is_written_with_any_status_given_methods", t_allow_is_written_with_any_status_given_methods},
            {"a_status_the_writer_cannot_express_writes_nothing", t_a_status_the_writer_cannot_express_writes_nothing},
            {"a_status_without_a_reason_has_an_empty_reason", t_a_status_without_a_reason_has_an_empty_reason},
            {"the_answer_is_appended", t_the_answer_is_appended},
            {"an_answer_that_does_not_fit_leaves_the_buffer_as_it_was", t_an_answer_that_does_not_fit_leaves_the_buffer_as_it_was},
            {"a_full_buffer_takes_nothing_more", t_a_full_buffer_takes_nothing_more})
