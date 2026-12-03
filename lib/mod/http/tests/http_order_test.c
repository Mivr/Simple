#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"

static bool open_mcp(void) {
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    return http_bench_preset();
}

static bool refusal_answers(uint8_t reason, uint16_t status, const http_bench_request *request, const char *bytes) {
    http_refused event = http_bench_refusal(reason, status);
    if (!open_mcp() || http_bench_refuse(&event, request) != EVTEST_OK) return false;
    return http_bench_answers(http_bench_conn, bytes);
}

static http_bench_request ask_at(const char *path, uint8_t verb, int64_t time_us) {
    http_bench_request request = http_bench_ask(path, verb);
    request.time_us = time_us;
    return request;
}

static void t_a_frame_status_wins_over_unknown_time(ctest_t *test) {
    http_bench_request request = ask_at("", 0, INT64_MIN);
    CHECK(test, refusal_answers(HTTP_REFUSED_FRAME, 413, &request, http_answer_413));
    CHECK(test, refusal_answers(HTTP_REFUSED_FRAME, 400, &request, http_answer_400));
}

static void t_a_frame_status_wins_over_a_path_and_method_no_row_takes(ctest_t *test) {
    http_bench_request request = ask_at("/other", 0, INT64_MIN);
    CHECK(test, refusal_answers(HTTP_REFUSED_FRAME, 431, &request, http_answer_431));
    request = ask_at("/mcp", 0, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_FRAME, 505, &request, http_answer_505));
}

static void t_unknown_time_wins_over_a_forged_token(ctest_t *test) {
    http_bench_request request = ask_at("", 1, INT64_MIN);
    CHECK(test, refusal_answers(HTTP_REFUSED_FORGED, 403, &request, http_answer_503));
}

static void t_unknown_time_wins_over_a_bad_origin(ctest_t *test) {
    http_bench_request request = ask_at("", 2, INT64_MIN);
    CHECK(test, refusal_answers(HTTP_REFUSED_ORIGIN, 403, &request, http_answer_503));
}

static void t_unknown_time_wins_over_an_unknown_path(ctest_t *test) {
    http_bench_request request = ask_at("/other", 1, INT64_MIN);
    CHECK(test, refusal_answers(HTTP_REFUSED_ENDPOINT, 0, &request, http_answer_503));
}

static void t_unknown_time_wins_over_a_wrong_method(ctest_t *test) {
    http_bench_request request = ask_at("/mcp", 2, INT64_MIN);
    CHECK(test, refusal_answers(HTTP_REFUSED_ENDPOINT, 0, &request, http_answer_503));
}

static void t_forged_token_on_an_unknown_path_is_403_not_404(ctest_t *test) {
    http_bench_request request = ask_at("/other", 1, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_FORGED, 403, &request, http_answer_403));
    request = ask_at("/.well-known/oauth-authorization-server", 2, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_FORGED, 403, &request, http_answer_403));
}

static void t_forged_token_with_a_wrong_method_is_403_not_405(ctest_t *test) {
    http_bench_request request = ask_at("/mcp", 2, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_FORGED, 403, &request, http_answer_403));
}

static void t_bad_origin_on_a_known_path_and_wrong_method_is_403(ctest_t *test) {
    http_bench_request request = ask_at("/mcp", 2, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_ORIGIN, 403, &request, http_answer_403));
}

static void t_bad_origin_on_an_unknown_path_is_403_not_404(ctest_t *test) {
    http_bench_request request = ask_at("/register", 1, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_ORIGIN, 403, &request, http_answer_403));
}

static void t_an_unknown_path_with_a_method_no_row_takes_is_404(ctest_t *test) {
    http_bench_request request = ask_at("/other", 2, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_ENDPOINT, 0, &request, http_answer_404));
    request = ask_at("/other", 8, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_ENDPOINT, 0, &request, http_answer_404));
}

static void t_unknown_time_wins_over_rows_that_no_longer_match(ctest_t *test) {
    http_received event = http_bench_receipt();
    http_bench_request request = ask_at("/other", 2, INT64_MIN);
    CHECK(test, open_mcp());
    CHECK_EQ_I64(test, http_bench_receive(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503));
}

static void t_unsynced_reason_is_503_whatever_the_path(ctest_t *test) {
    http_bench_request request = ask_at("/other", 2, http_bench_time);
    CHECK(test, refusal_answers(HTTP_REFUSED_UNSYNCED, 503, &request, http_answer_503));
}

CTEST_SUITE("http_order",
            {"a_frame_status_wins_over_unknown_time", t_a_frame_status_wins_over_unknown_time},
            {"a_frame_status_wins_over_a_path_and_method_no_row_takes",
             t_a_frame_status_wins_over_a_path_and_method_no_row_takes},
            {"unknown_time_wins_over_a_forged_token", t_unknown_time_wins_over_a_forged_token},
            {"unknown_time_wins_over_a_bad_origin", t_unknown_time_wins_over_a_bad_origin},
            {"unknown_time_wins_over_an_unknown_path", t_unknown_time_wins_over_an_unknown_path},
            {"unknown_time_wins_over_a_wrong_method", t_unknown_time_wins_over_a_wrong_method},
            {"forged_token_on_an_unknown_path_is_403_not_404", t_forged_token_on_an_unknown_path_is_403_not_404},
            {"forged_token_with_a_wrong_method_is_403_not_405", t_forged_token_with_a_wrong_method_is_403_not_405},
            {"bad_origin_on_a_known_path_and_wrong_method_is_403", t_bad_origin_on_a_known_path_and_wrong_method_is_403},
            {"bad_origin_on_an_unknown_path_is_403_not_404", t_bad_origin_on_an_unknown_path_is_403_not_404},
            {"an_unknown_path_with_a_method_no_row_takes_is_404", t_an_unknown_path_with_a_method_no_row_takes_is_404},
            {"unknown_time_wins_over_rows_that_no_longer_match", t_unknown_time_wins_over_rows_that_no_longer_match},
            {"unsynced_reason_is_503_whatever_the_path", t_unsynced_reason_is_503_whatever_the_path})
