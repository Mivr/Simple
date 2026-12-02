#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

enum {
    LARGEST_BODY = 131072,
    LARGEST_ANSWER = 131328,
    LARGEST_HEAD = 94,
    TODAY_LIST_BODY = 61272,
    TODAY_LIST_HEAD = 93,
    BYTE_VALUES = 256,
    RESULT_ANSWER = 126
};

static const char result_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{}}";
static const char result_answer[] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 36\r\nConnection: close\r\n\r\n"
                                    "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{}}";
static const char empty_answer[] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static char body_bytes[LARGEST_BODY];
static char answer_bytes[LARGEST_ANSWER];

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static bool written_with_room(uint16_t status, core_str_t body, size_t room, core_buf_t *answer) {
    return core_buf_init(answer, answer_bytes, room) && httproute_write_json(status, body, answer);
}

static bool fits_exactly(uint16_t status, core_str_t body, size_t need) {
    core_buf_t answer;
    if (written_with_room(status, body, need, &answer) || core_buf_len(&answer) != 0) {
        return false;
    }
    return written_with_room(status, body, need + 1u, &answer) && core_buf_len(&answer) == need;
}

static bool holds_head_and_body(core_str_t written, const char *head, core_str_t body) {
    size_t head_len = strlen(head);
    if (written.len != head_len + body.len || memcmp(written.ptr, head, head_len) != 0) {
        return false;
    }
    return body.len == 0 || memcmp(written.ptr + head_len, body.ptr, body.len) == 0;
}

static core_str_t patterned_body(size_t len) {
    for (size_t index = 0; index < len; index++) {
        body_bytes[index] = (char)(index * 7u % 251u);
    }
    return (core_str_t){body_bytes, len};
}

static void t_a_json_answer_has_type_length_close_and_body(ctest_t *test) {
    CHECK(test, routekit_is(routekit_json_written(200, text_of(result_body)), result_answer));
    CHECK_EQ_U64(test, strlen(result_answer), RESULT_ANSWER);
}

static void t_every_status_today_answers_with_a_body(ctest_t *test) {
    static const uint16_t statuses[] = {400, 404, 500};
    static const char *const bodies[] = {
        "{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32700,\"message\":\"Parse error\"}}",
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"error\":{\"code\":-32601,\"message\":\"Method not found\"}}",
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"error\":{\"code\":-32603,\"message\":\"Internal error\"}}"};
    static const char *const heads[] = {
        "HTTP/1.1 400 Bad Request\r\nContent-Type: application/json\r\nContent-Length: 75\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nContent-Length: 77\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 500 Internal Server Error\r\nContent-Type: application/json\r\nContent-Length: 75\r\nConnection: close\r\n\r\n"};
    CHECK(test, routekit_is(routekit_json_written(200, text_of(result_body)), result_answer));
    for (size_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        core_str_t written = routekit_json_written(statuses[index], text_of(bodies[index]));
        CHECK(test, written.ptr != NULL && holds_head_and_body(written, heads[index], text_of(bodies[index])));
    }
}

static void t_an_empty_body_is_written_with_length_zero(ctest_t *test) {
    CHECK(test, routekit_is(routekit_json_written(200, (core_str_t){NULL, 0}), empty_answer));
    CHECK(test, routekit_is(routekit_json_written(200, (core_str_t){"", 0}), empty_answer));
}

static void t_every_byte_value_of_the_body_is_copied(ctest_t *test) {
    static const char head[] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 256\r\nConnection: close\r\n\r\n";
    char every[BYTE_VALUES];
    core_buf_t answer;
    for (size_t index = 0; index < sizeof every; index++) {
        every[index] = (char)index;
    }
    CHECK(test, written_with_room(200, (core_str_t){every, sizeof every}, sizeof answer_bytes, &answer));
    CHECK(test, holds_head_and_body(core_buf_str(&answer), head, (core_str_t){every, sizeof every}));
}

static void t_an_answer_one_byte_too_large_for_the_buffer_writes_nothing(ctest_t *test) {
    CHECK(test, fits_exactly(200, text_of(result_body), RESULT_ANSWER));
    CHECK(test, fits_exactly(200, (core_str_t){NULL, 0}, strlen(empty_answer)));
    CHECK(test, fits_exactly(200, patterned_body(LARGEST_BODY), LARGEST_HEAD + LARGEST_BODY));
}

static void t_a_buffer_that_does_not_fit_keeps_what_it_held(ctest_t *test) {
    core_buf_t answer;
    CHECK(test, core_buf_init(&answer, answer_bytes, 7 + RESULT_ANSWER));
    core_buf_put_str(&answer, text_of("before|"));
    CHECK(test, !httproute_write_json(200, text_of(result_body), &answer));
    CHECK(test, routekit_is(core_buf_str(&answer), "before|"));
    CHECK(test, core_buf_init(&answer, answer_bytes, 8 + RESULT_ANSWER));
    core_buf_put_str(&answer, text_of("before|"));
    CHECK(test, httproute_write_json(200, text_of(result_body), &answer));
    CHECK(test, core_str_eq((core_str_t){core_buf_str(&answer).ptr + 7, RESULT_ANSWER}, text_of(result_answer)));
}

static void t_an_empty_buffer_takes_nothing(ctest_t *test) {
    core_buf_t answer;
    CHECK(test, core_buf_init(&answer, NULL, 0));
    CHECK(test, !httproute_write_json(200, (core_str_t){NULL, 0}, &answer));
    CHECK_EQ_U64(test, core_buf_len(&answer), 0);
    CHECK(test, core_buf_init(&answer, answer_bytes, 1));
    CHECK(test, !httproute_write_json(200, (core_str_t){NULL, 0}, &answer));
    CHECK_EQ_U64(test, core_buf_len(&answer), 0);
}

static void t_the_largest_body_fits_the_largest_answer(ctest_t *test) {
    static const char head[] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 131072\r\nConnection: close\r\n\r\n";
    core_str_t body = patterned_body(LARGEST_BODY);
    core_buf_t answer;
    CHECK(test, written_with_room(200, body, sizeof answer_bytes, &answer));
    CHECK(test, holds_head_and_body(core_buf_str(&answer), head, body));
    CHECK_EQ_U64(test, sizeof head - 1u, LARGEST_HEAD);
}

static void t_today_s_tools_list_has_a_93_byte_head(ctest_t *test) {
    static const char head[] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 61272\r\nConnection: close\r\n\r\n";
    core_str_t body = patterned_body(TODAY_LIST_BODY);
    core_buf_t answer;
    CHECK(test, written_with_room(200, body, sizeof answer_bytes, &answer));
    CHECK(test, holds_head_and_body(core_buf_str(&answer), head, body));
    CHECK_EQ_U64(test, core_buf_len(&answer), TODAY_LIST_HEAD + TODAY_LIST_BODY);
}

static void t_the_json_answer_is_appended(ctest_t *test) {
    core_buf_t answer;
    CHECK(test, core_buf_init(&answer, answer_bytes, sizeof answer_bytes));
    core_buf_put_str(&answer, text_of("before|"));
    CHECK(test, httproute_write_json(200, text_of(result_body), &answer));
    CHECK(test, core_str_starts_with(core_buf_str(&answer), text_of("before|HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n")));
    CHECK_EQ_U64(test, core_buf_len(&answer), 7 + RESULT_ANSWER);
}

static void t_a_status_the_writer_cannot_express_writes_nothing(ctest_t *test) {
    static const uint16_t refused[] = {0, 100, 199, 204, 304, 600, 999, 65535};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, routekit_json_written(refused[index], text_of(result_body)).ptr == NULL);
    }
}

static void t_a_status_without_a_reason_has_an_empty_reason(ctest_t *test) {
    CHECK(test, routekit_is(routekit_json_written(299, text_of("{}")),
                            "HTTP/1.1 299 \r\nContent-Type: application/json\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}"));
}

static void t_an_unreadable_body_or_no_buffer_writes_nothing(ctest_t *test) {
    CHECK(test, routekit_json_written(200, (core_str_t){NULL, 5}).ptr == NULL);
    CHECK(test, !httproute_write_json(200, text_of(result_body), NULL));
}

CTEST_SUITE("httproute_json",
            {"a_json_answer_has_type_length_close_and_body", t_a_json_answer_has_type_length_close_and_body},
            {"every_status_today_answers_with_a_body", t_every_status_today_answers_with_a_body},
            {"an_empty_body_is_written_with_length_zero", t_an_empty_body_is_written_with_length_zero},
            {"every_byte_value_of_the_body_is_copied", t_every_byte_value_of_the_body_is_copied},
            {"an_answer_one_byte_too_large_for_the_buffer_writes_nothing", t_an_answer_one_byte_too_large_for_the_buffer_writes_nothing},
            {"a_buffer_that_does_not_fit_keeps_what_it_held", t_a_buffer_that_does_not_fit_keeps_what_it_held},
            {"an_empty_buffer_takes_nothing", t_an_empty_buffer_takes_nothing},
            {"the_largest_body_fits_the_largest_answer", t_the_largest_body_fits_the_largest_answer},
            {"today_s_tools_list_has_a_93_byte_head", t_today_s_tools_list_has_a_93_byte_head},
            {"the_json_answer_is_appended", t_the_json_answer_is_appended},
            {"a_status_the_writer_cannot_express_writes_nothing", t_a_status_the_writer_cannot_express_writes_nothing},
            {"a_status_without_a_reason_has_an_empty_reason", t_a_status_without_a_reason_has_an_empty_reason},
            {"an_unreadable_body_or_no_buffer_writes_nothing", t_an_unreadable_body_or_no_buffer_writes_nothing})
