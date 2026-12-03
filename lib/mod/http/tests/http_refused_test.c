#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"

static bool refused_answers(uint8_t reason, uint16_t status, http_bench_request request, const char *bytes) {
    http_refused event = http_bench_refusal(reason, status);
    request.stored = reason < HTTP_REFUSED_FRAME || reason > HTTP_REFUSED_ENDPOINT || status > HTTP_STATUS_MAX;
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    if (!http_bench_preset() || http_bench_refuse(&event, &request) != EVTEST_OK) return false;
    return http_bench_answers(http_bench_conn, bytes);
}

static void t_frame_400_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 400, http_bench_ask("", 0), http_answer_400));
}

static void t_frame_411_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 411, http_bench_ask("", 0), http_answer_411));
}

static void t_frame_413_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 413, http_bench_ask("", 0), http_answer_413));
}

static void t_frame_431_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 431, http_bench_ask("", 0), http_answer_431));
}

static void t_frame_501_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 501, http_bench_ask("", 0), http_answer_501));
}

static void t_frame_505_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 505, http_bench_ask("", 0), http_answer_505));
}

static void t_frame_500_of_the_edge_failure_is_answered_as_it_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 500, http_bench_ask("", 0), http_answer_500));
}

static void t_frame_status_outside_the_framing_set_is_written_as_is(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 200, http_bench_ask("", 0), http_answer_200));
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 299, http_bench_ask("", 0), http_answer_299));
}

static void t_frame_status_no_writer_takes_is_the_bare_500(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 0, http_bench_ask("", 0), http_answer_500));
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 199, http_bench_ask("", 0), http_answer_500));
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 204, http_bench_ask("", 0), http_answer_500));
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 304, http_bench_ask("", 0), http_answer_500));
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, 600, http_bench_ask("", 0), http_answer_500));
    CHECK(test, refused_answers(HTTP_REFUSED_FRAME, UINT16_MAX, http_bench_ask("", 0), http_answer_500));
}

static void t_unsynced_reason_is_503(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_UNSYNCED, 503, http_bench_ask("", 1), http_answer_503));
}

static void t_forged_reason_is_403(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_FORGED, 403, http_bench_ask("", 1), http_answer_403));
}

static void t_origin_reason_is_403(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_ORIGIN, 403, http_bench_ask("", 1), http_answer_403));
}

static void t_endpoint_reason_on_a_path_no_row_holds_is_404(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_ENDPOINT, 0, http_bench_ask("/other", 1), http_answer_404));
}

static void t_endpoint_reason_with_a_method_the_row_lacks_is_405(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_ENDPOINT, 0, http_bench_ask("/mcp", 2), http_answer_405_post));
    CHECK(test, refused_answers(HTTP_REFUSED_ENDPOINT, 0, http_bench_ask("/mcp", 8), http_answer_405_post));
}

static void t_endpoint_reason_on_a_row_that_now_serves_is_404(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_ENDPOINT, 0, http_bench_ask("/mcp", 1), http_answer_404));
}

static void t_the_status_of_reasons_two_to_five_is_not_read(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_UNSYNCED, 200, http_bench_ask("", 1), http_answer_503));
    CHECK(test, refused_answers(HTTP_REFUSED_FORGED, 405, http_bench_ask("", 1), http_answer_403));
    CHECK(test, refused_answers(HTTP_REFUSED_ORIGIN, 0, http_bench_ask("", 1), http_answer_403));
    CHECK(test, refused_answers(HTTP_REFUSED_ENDPOINT, 400, http_bench_ask("/other", 1), http_answer_404));
}

static void t_reason_zero_is_the_bare_500(ctest_t *test) {
    CHECK(test, refused_answers(0, 0, http_bench_ask("", 1), http_answer_500));
}

static void t_reason_six_one_past_the_last_is_the_bare_500(ctest_t *test) {
    CHECK(test, refused_answers(HTTP_REFUSED_ENDPOINT + 1, 0, http_bench_ask("/mcp", 2), http_answer_500));
}

static void t_reason_255_is_the_bare_500(ctest_t *test) {
    CHECK(test, refused_answers(UINT8_MAX, 403, http_bench_ask("", 1), http_answer_500));
}

static void t_unknown_reason_with_unknown_time_is_503(ctest_t *test) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_ENDPOINT + 1, 0);
    http_bench_request request = http_bench_ask("", 1);
    request.stored = true;
    request.time_us = INT64_MIN;
    CHECK(test, http_bench_open());
    CHECK_EQ_I64(test, http_bench_refuse(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503));
}

CTEST_SUITE("http_refused",
            {"frame_400_is_answered_as_it_is", t_frame_400_is_answered_as_it_is},
            {"frame_411_is_answered_as_it_is", t_frame_411_is_answered_as_it_is},
            {"frame_413_is_answered_as_it_is", t_frame_413_is_answered_as_it_is},
            {"frame_431_is_answered_as_it_is", t_frame_431_is_answered_as_it_is},
            {"frame_501_is_answered_as_it_is", t_frame_501_is_answered_as_it_is},
            {"frame_505_is_answered_as_it_is", t_frame_505_is_answered_as_it_is},
            {"frame_500_of_the_edge_failure_is_answered_as_it_is", t_frame_500_of_the_edge_failure_is_answered_as_it_is},
            {"frame_status_outside_the_framing_set_is_written_as_is",
             t_frame_status_outside_the_framing_set_is_written_as_is},
            {"frame_status_no_writer_takes_is_the_bare_500", t_frame_status_no_writer_takes_is_the_bare_500},
            {"unsynced_reason_is_503", t_unsynced_reason_is_503},
            {"forged_reason_is_403", t_forged_reason_is_403},
            {"origin_reason_is_403", t_origin_reason_is_403},
            {"endpoint_reason_on_a_path_no_row_holds_is_404", t_endpoint_reason_on_a_path_no_row_holds_is_404},
            {"endpoint_reason_with_a_method_the_row_lacks_is_405", t_endpoint_reason_with_a_method_the_row_lacks_is_405},
            {"endpoint_reason_on_a_row_that_now_serves_is_404", t_endpoint_reason_on_a_row_that_now_serves_is_404},
            {"the_status_of_reasons_two_to_five_is_not_read", t_the_status_of_reasons_two_to_five_is_not_read},
            {"reason_zero_is_the_bare_500", t_reason_zero_is_the_bare_500},
            {"reason_six_one_past_the_last_is_the_bare_500", t_reason_six_one_past_the_last_is_the_bare_500},
            {"reason_255_is_the_bare_500", t_reason_255_is_the_bare_500},
            {"unknown_reason_with_unknown_time_is_503", t_unknown_reason_with_unknown_time_is_503})
