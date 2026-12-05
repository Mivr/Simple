#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"
#include "lib/mod/http/tests/http_direct.h"

static const declare_endpoint owed_endpoints[] = {{.path = "/mcp", .verbs = HTTP_BENCH_POST, .serve = 1}};
static const declare_family owed_families[] = {{.name = "lamps", .title = "Lamps", .summary = "Lamps.", .order = 0}};
static const declare_table owing = {.endpoints = owed_endpoints, .families = owed_families, .endpoint_count = 1,
                                    .family_count = 1};
static const declare_table settled = {.endpoints = owed_endpoints, .endpoint_count = 1};

static endpoints_state before;
static http_direct_book book;

static bool open_with(const declare_table *front) {
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    return http_bench_preset() && http_bench_front(front);
}

static evtest_rc receive_at(const char *path, uint8_t verb, int64_t time_us) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask(path, verb);
    request.time_us = time_us;
    return http_bench_receive(&event, &request);
}

static evtest_rc refuse_at(uint8_t reason, uint16_t status, const char *path, int64_t time_us) {
    http_refused event = http_bench_refusal(reason, status);
    http_bench_request request = http_bench_ask(path, 1);
    request.time_us = time_us;
    return http_bench_refuse(&event, &request);
}

static bool refusal_is(uint8_t reason, uint16_t status, int64_t time_us, const char *bytes) {
    return refuse_at(reason, status, "/other", time_us) == EVTEST_OK && http_bench_answers(http_bench_conn, bytes);
}

static void t_a_request_before_complete_is_answered_503_with_retry_after(ctest_t *test) {
    CHECK(test, open_with(&owing));
    CHECK_EQ_I64(test, receive_at("/mcp", 1, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503_retry));
    CHECK(test, open_with(&settled));
    CHECK_EQ_I64(test, receive_at("/mcp", 1, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_silent());
}

static void t_the_503_comes_after_framing_and_before_403_404_405(ctest_t *test) {
    CHECK(test, open_with(&owing));
    CHECK(test, refusal_is(HTTP_REFUSED_FRAME, 431, http_bench_time, http_answer_431));
    CHECK(test, refusal_is(HTTP_REFUSED_FRAME, 400, INT64_MIN, http_answer_400));
    CHECK(test, refusal_is(HTTP_REFUSED_UNSYNCED, 0, http_bench_time, http_answer_503));
    CHECK(test, refusal_is(HTTP_REFUSED_FORGED, 0, INT64_MIN, http_answer_503));
    CHECK(test, refusal_is(HTTP_REFUSED_FORGED, 0, http_bench_time, http_answer_503_retry));
    CHECK(test, refusal_is(HTTP_REFUSED_ORIGIN, 0, http_bench_time, http_answer_503_retry));
    CHECK(test, refusal_is(HTTP_REFUSED_ENDPOINT, 0, http_bench_time, http_answer_503_retry));
}

static void t_a_receipt_is_the_503_before_404_and_405_after_the_clock(ctest_t *test) {
    CHECK(test, open_with(&owing));
    CHECK_EQ_I64(test, receive_at("/other", 1, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503_retry));
    CHECK_EQ_I64(test, receive_at("/mcp", 2, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503_retry));
    CHECK_EQ_I64(test, receive_at("/mcp", 1, INT64_MIN), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503));
}

static void t_once_complete_the_answers_are_todays(ctest_t *test) {
    CHECK(test, open_with(&settled));
    CHECK(test, refusal_is(HTTP_REFUSED_FORGED, 0, http_bench_time, http_answer_403));
    CHECK(test, refusal_is(HTTP_REFUSED_ORIGIN, 0, http_bench_time, http_answer_403));
    CHECK(test, refusal_is(HTTP_REFUSED_ENDPOINT, 0, http_bench_time, http_answer_404));
    CHECK(test, refusal_is(HTTP_REFUSED_UNSYNCED, 0, http_bench_time, http_answer_503));
    CHECK_EQ_I64(test, receive_at("/mcp", 2, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_post));
}

static void t_a_view_without_the_front_table_is_never_complete(ctest_t *test) {
    static const declare_endpoint far_endpoints[] = {{.path = "/far", .verbs = HTTP_BENCH_POST, .serve = 1}};
    static const declare_table far = {.endpoints = far_endpoints, .endpoint_count = 1};
    CHECK(test, open_with(&far));
    CHECK_EQ_I64(test, receive_at("/mcp", 1, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503_retry));
}

static void t_a_served_row_that_does_not_serve_mcp_is_500(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    http_bench_scene()->rows.endpoints[0].serve = 2;
    CHECK(test, http_bench_preset());
    CHECK_EQ_I64(test, receive_at("/mcp", 1, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_500));
    CHECK(test, refusal_is(HTTP_REFUSED_ENDPOINT, 0, http_bench_time, http_answer_404));
}

static void t_parts_that_do_not_cut_the_tail_are_500(ctest_t *test) {
    static const unsigned char tail[] = {'/', 'm', 'c', 'p', 'k', 'i', 'd', 'k', 'e', 'y', 's'};
    http_direct_scene scene = {.table = http_bench_scene(), .read_bytes = sizeof(endpoints_state), .front = &settled,
                               .tail = tail, .tail_bytes = sizeof tail, .time_us = http_bench_time};
    http_received event = http_bench_receipt();
    CHECK(test, open_with(&settled));
    event.path_bytes = 4;
    event.kid_bytes = 3;
    memset(&book, 0, sizeof book);
    book.scratch_bytes = sizeof(http_route_scratch);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, http_bench_conn, http_answer_500));
    event.kid_bytes = 7;
    memset(&book, 0, sizeof book);
    book.scratch_bytes = sizeof(http_route_scratch);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_caller_cannot_change_completeness(ctest_t *test) {
    static const uint8_t reasons[] = {HTTP_REFUSED_FRAME, HTTP_REFUSED_UNSYNCED, HTTP_REFUSED_FORGED, HTTP_REFUSED_ORIGIN,
                                      HTTP_REFUSED_ENDPOINT, 0, 6, 255};
    CHECK(test, open_with(&owing));
    memcpy(&before, http_bench_table_now(), sizeof before);
    for (uint32_t index = 0; index < sizeof reasons; index++) {
        http_refused event = http_bench_refusal(reasons[index], 400);
        http_bench_request request = http_bench_ask("/mcp", 1);
        request.stored = true;
        CHECK_EQ_I64(test, http_bench_refuse(&event, &request), EVTEST_OK);
        CHECK_EQ_I64(test, evtest_kit_fold_outputs(http_bench_kit()), EVTEST_OK);
        CHECK_EQ_I64(test, receive_at("/mcp", (uint8_t)(index % 7u + 1u), http_bench_time), EVTEST_OK);
        CHECK_EQ_I64(test, evtest_kit_fold_outputs(http_bench_kit()), EVTEST_OK);
    }
    CHECK(test, memcmp(&before, http_bench_table_now(), sizeof before) == 0);
    CHECK(test, memcmp(&owing, http_bench_front_now(), sizeof owing) == 0);
    CHECK_EQ_I64(test, receive_at("/mcp", 1, http_bench_time), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_503_retry));
}

CTEST_SUITE("http_declaring",
            {"a_request_before_complete_is_answered_503_with_retry_after",
             t_a_request_before_complete_is_answered_503_with_retry_after},
            {"the_503_comes_after_framing_and_before_403_404_405", t_the_503_comes_after_framing_and_before_403_404_405},
            {"a_receipt_is_the_503_before_404_and_405_after_the_clock",
             t_a_receipt_is_the_503_before_404_and_405_after_the_clock},
            {"once_complete_the_answers_are_todays", t_once_complete_the_answers_are_todays},
            {"a_view_without_the_front_table_is_never_complete", t_a_view_without_the_front_table_is_never_complete},
            {"a_served_row_that_does_not_serve_mcp_is_500", t_a_served_row_that_does_not_serve_mcp_is_500},
            {"parts_that_do_not_cut_the_tail_are_500", t_parts_that_do_not_cut_the_tail_are_500},
            {"a_caller_cannot_change_completeness", t_a_caller_cannot_change_completeness})
