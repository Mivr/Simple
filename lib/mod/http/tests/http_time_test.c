#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"

static const int64_t known_times[] = {INT64_MIN + 1, -1000000, -1, 0, 1, 1764965000000000, 4102444800000000,
                                      INT64_MAX - 1, INT64_MAX};

static bool open_mcp(void) {
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    return http_bench_preset();
}

static bool received_at(int64_t time_us, const char *path, uint8_t verb) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask(path, verb);
    request.time_us = time_us;
    return open_mcp() && http_bench_receive(&event, &request) == EVTEST_OK;
}

static bool refused_at(int64_t time_us, uint8_t reason, const char *path, uint8_t verb) {
    http_refused event = http_bench_refusal(reason, reason == HTTP_REFUSED_ENDPOINT ? 0 : 403);
    http_bench_request request = http_bench_ask(path, verb);
    request.time_us = time_us;
    return open_mcp() && http_bench_refuse(&event, &request) == EVTEST_OK;
}

static void t_received_at_unknown_time_is_503_even_when_served(ctest_t *test) {
    CHECK(test, received_at(INT64_MIN, "/mcp", 1));
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503));
}

static void t_received_at_any_known_time_is_served_without_output(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof known_times / sizeof known_times[0]; index++) {
        CHECK(test, received_at(known_times[index], "/mcp", 1));
        CHECK(test, http_bench_silent());
    }
}

static void t_received_at_any_known_time_still_gets_404(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof known_times / sizeof known_times[0]; index++) {
        CHECK(test, received_at(known_times[index], "/other", 1));
        CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
    }
}

static void t_refused_at_unknown_time_is_503_for_reasons_two_to_five(ctest_t *test) {
    for (uint8_t reason = HTTP_REFUSED_UNSYNCED; reason <= HTTP_REFUSED_ENDPOINT; reason++) {
        CHECK(test, refused_at(INT64_MIN, reason, "/mcp", 2));
        CHECK(test, http_bench_answers(http_bench_conn, http_answer_503));
    }
}

static void t_refused_at_any_known_time_is_not_503(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof known_times / sizeof known_times[0]; index++) {
        CHECK(test, refused_at(known_times[index], HTTP_REFUSED_FORGED, "", 1));
        CHECK(test, http_bench_answers(http_bench_conn, http_answer_403));
        CHECK(test, refused_at(known_times[index], HTTP_REFUSED_ENDPOINT, "/mcp", 2));
        CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_post));
    }
}

CTEST_SUITE("http_time",
            {"received_at_unknown_time_is_503_even_when_served", t_received_at_unknown_time_is_503_even_when_served},
            {"received_at_any_known_time_is_served_without_output",
             t_received_at_any_known_time_is_served_without_output},
            {"received_at_any_known_time_still_gets_404", t_received_at_any_known_time_still_gets_404},
            {"refused_at_unknown_time_is_503_for_reasons_two_to_five",
             t_refused_at_unknown_time_is_503_for_reasons_two_to_five},
            {"refused_at_any_known_time_is_not_503", t_refused_at_any_known_time_is_not_503})
