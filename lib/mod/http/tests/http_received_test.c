#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"

static bool open_with_two_rows(void) {
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    http_bench_add_row(1, "/status", HTTP_BENCH_GET | HTTP_BENCH_HEAD);
    return http_bench_preset();
}

static evtest_rc receive(const char *path, uint8_t verb) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask(path, verb);
    return http_bench_receive(&event, &request);
}

static void t_a_request_the_rows_still_serve_has_no_output(ctest_t *test) {
    CHECK(test, open_with_two_rows());
    CHECK_EQ_I64(test, receive("/mcp", 1), EVTEST_OK);
    CHECK(test, http_bench_silent());
    CHECK_EQ_I64(test, receive("/status", 2), EVTEST_OK);
    CHECK(test, http_bench_silent());
    CHECK_EQ_I64(test, receive("/status", 3), EVTEST_OK);
    CHECK(test, http_bench_silent());
}

static void t_received_on_a_path_no_row_holds_any_more_is_404(ctest_t *test) {
    CHECK(test, open_with_two_rows());
    CHECK_EQ_I64(test, receive("/other", 1), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
    CHECK_EQ_I64(test, receive("/mcp/", 1), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
    CHECK_EQ_I64(test, receive("/MCP", 1), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
}

static void t_received_with_a_method_the_row_no_longer_takes_is_405(ctest_t *test) {
    CHECK(test, open_with_two_rows());
    CHECK_EQ_I64(test, receive("/mcp", 2), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_post));
    CHECK_EQ_I64(test, receive("/status", 1), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_get_head));
    CHECK_EQ_I64(test, receive("/status", 8), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_get_head));
}

static void t_received_with_unknown_time_is_503(ctest_t *test) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask("/mcp", 1);
    request.time_us = INT64_MIN;
    CHECK(test, open_with_two_rows());
    CHECK_EQ_I64(test, http_bench_receive(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503));
}

static void t_received_against_an_empty_table_is_404(ctest_t *test) {
    CHECK(test, http_bench_open());
    CHECK_EQ_I64(test, receive("/mcp", 1), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
}

static void t_the_query_string_is_not_part_of_the_path(ctest_t *test) {
    CHECK(test, open_with_two_rows());
    CHECK_EQ_I64(test, receive("/mcp?debug=1", 1), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
}

static void t_parts_after_the_path_are_not_read_as_the_path(ctest_t *test) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask("/mcp/status", 1);
    CHECK(test, open_with_two_rows());
    event.path_bytes = 4;
    event.kid_bytes = 7;
    CHECK_EQ_I64(test, http_bench_deliver(HTTP_BENCH_RECEIVED_KIND, &event, sizeof event, &request), EVTEST_OK);
    CHECK(test, http_bench_silent());
    event.path_bytes = 0;
    event.kid_bytes = 11;
    CHECK_EQ_I64(test, http_bench_deliver(HTTP_BENCH_RECEIVED_KIND, &event, sizeof event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
}

static void t_a_refusal_reads_its_path_before_its_kid(ctest_t *test) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_ENDPOINT, 0);
    http_bench_request request = http_bench_ask("/status/mcp", 1);
    CHECK(test, open_with_two_rows());
    event.path_bytes = 7;
    event.kid_bytes = 4;
    CHECK_EQ_I64(test, http_bench_deliver(HTTP_BENCH_REFUSED_KIND, &event, sizeof event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_get_head));
}

CTEST_SUITE("http_received",
            {"a_request_the_rows_still_serve_has_no_output", t_a_request_the_rows_still_serve_has_no_output},
            {"received_on_a_path_no_row_holds_any_more_is_404", t_received_on_a_path_no_row_holds_any_more_is_404},
            {"received_with_a_method_the_row_no_longer_takes_is_405",
             t_received_with_a_method_the_row_no_longer_takes_is_405},
            {"received_with_unknown_time_is_503", t_received_with_unknown_time_is_503},
            {"received_against_an_empty_table_is_404", t_received_against_an_empty_table_is_404},
            {"the_query_string_is_not_part_of_the_path", t_the_query_string_is_not_part_of_the_path},
            {"parts_after_the_path_are_not_read_as_the_path", t_parts_after_the_path_are_not_read_as_the_path},
            {"a_refusal_reads_its_path_before_its_kid", t_a_refusal_reads_its_path_before_its_kid})
