#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"

static bool open_mcp(void) {
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    return http_bench_preset();
}

static bool first_send(http_send *send, ev_head *head, const unsigned char **bytes) {
    const unsigned char *payload = NULL;
    if (evtest_output_count(&http_bench_kit()->bench) != 1) return false;
    if (!evtest_output(&http_bench_kit()->bench, 0, head, &payload) || payload == NULL) return false;
    memcpy(send, payload, sizeof *send);
    *bytes = payload + sizeof *send;
    return head->kind == HTTP_BENCH_SEND_KIND;
}

static void t_the_send_record_is_the_whole_answer_in_one_last_part(ctest_t *test) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_ORIGIN, 403);
    http_bench_request request = http_bench_ask("", 1);
    http_send send;
    ev_head head;
    const unsigned char *bytes = NULL;
    CHECK(test, open_mcp());
    event.conn = UINT64_MAX;
    CHECK_EQ_I64(test, http_bench_refuse(&event, &request), EVTEST_OK);
    CHECK(test, first_send(&send, &head, &bytes));
    CHECK_EQ_U64(test, send.conn, UINT64_MAX);
    CHECK_EQ_U64(test, send.offset, 0);
    CHECK_EQ_U64(test, send.total, sizeof http_answer_403 - 1);
    CHECK_EQ_U64(test, send.bytes, sizeof http_answer_403 - 1);
    CHECK_EQ_U64(test, send.last, 1);
    CHECK(test, send.reserved[0] == 0 && send.reserved[1] == 0 && send.reserved[2] == 0);
    CHECK_EQ_U64(test, head.len, HTTP_SEND_BYTES + sizeof http_answer_403 - 1);
    CHECK_EQ_MEM(test, bytes, send.bytes, http_answer_403, sizeof http_answer_403 - 1);
}

static void t_the_answer_carries_the_request_conn_whatever_it_is(ctest_t *test) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_FORGED, 403);
    http_bench_request request = http_bench_ask("", 1);
    CHECK(test, open_mcp());
    event.conn = 0;
    CHECK_EQ_I64(test, http_bench_refuse(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(0, http_answer_403));
    event.conn = 0x0123456789ABCDEFu;
    CHECK_EQ_I64(test, http_bench_refuse(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(0x0123456789ABCDEFu, http_answer_403));
}

static void t_the_answer_is_caused_by_the_request_at_its_time(ctest_t *test) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask("/other", 1);
    uint64_t seq;
    CHECK(test, open_mcp());
    seq = evtest_next_seq(&http_bench_kit()->bench);
    CHECK_EQ_I64(test, http_bench_receive(&event, &request), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&http_bench_kit()->bench, seq, http_bench_time));
}

static void t_a_whole_step_answers_a_refusal_once(ctest_t *test) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_ENDPOINT, 0);
    unsigned char payload[HTTP_REFUSED_BYTES + 6];
    evtest_event input = {.kind = HTTP_BENCH_REFUSED_KIND, .len = sizeof payload, .payload = payload,
                          .time_us = http_bench_time, .stored = false};
    CHECK(test, open_mcp());
    event.path_bytes = 6;
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, "/other", 6);
    CHECK_EQ_I64(test, evtest_kit_step(http_bench_kit(), &input), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
}

static void t_a_whole_step_of_a_served_request_has_no_output(ctest_t *test) {
    http_received event = http_bench_receipt();
    unsigned char payload[HTTP_RECEIVED_BYTES + 4];
    evtest_event input = {.kind = HTTP_BENCH_RECEIVED_KIND, .len = sizeof payload, .payload = payload,
                          .time_us = http_bench_time, .stored = false};
    CHECK(test, open_mcp());
    event.path_bytes = 4;
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, "/mcp", 4);
    CHECK_EQ_I64(test, evtest_kit_step(http_bench_kit(), &input), EVTEST_OK);
    CHECK(test, http_bench_silent());
}

static void t_stored_verbs_out_of_range_are_405_on_a_known_path(ctest_t *test) {
    static const uint8_t verbs[] = {0, 9, 128, UINT8_MAX};
    http_received event = http_bench_receipt();
    http_bench_request request;
    CHECK(test, open_mcp());
    for (uint32_t index = 0; index < sizeof verbs; index++) {
        request = http_bench_ask("/mcp", verbs[index]);
        request.stored = true;
        CHECK_EQ_I64(test, http_bench_receive(&event, &request), EVTEST_OK);
        CHECK(test, http_bench_answers(http_bench_conn, http_answer_405_post));
        request = http_bench_ask("/other", verbs[index]);
        request.stored = true;
        CHECK_EQ_I64(test, http_bench_receive(&event, &request), EVTEST_OK);
        CHECK(test, http_bench_answers(http_bench_conn, http_answer_404));
    }
}

static void t_stored_fields_it_does_not_read_change_nothing(ctest_t *test) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask("/mcp", 1);
    request.stored = true;
    CHECK(test, open_mcp());
    memset(&event.check, 0xFF, sizeof event.check);
    event.check.reserved = 0;
    event.headers = UINT8_MAX;
    CHECK_EQ_I64(test, http_bench_receive(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_silent());
}

static void t_stored_refusal_fields_it_does_not_read_change_nothing(ctest_t *test) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_FORGED, UINT16_MAX);
    http_bench_request request = http_bench_ask("/other", UINT8_MAX);
    request.stored = true;
    CHECK(test, open_mcp());
    memset(&event.check, 0xFF, sizeof event.check);
    event.check.reserved = 0;
    event.head_bytes = UINT32_MAX;
    event.body_bytes = UINT32_MAX;
    CHECK_EQ_I64(test, http_bench_refuse(&event, &request), EVTEST_OK);
    CHECK(test, http_bench_answers(http_bench_conn, http_answer_403));
}

static void t_the_module_is_http_route_with_no_state(ctest_t *test) {
    CHECK_EQ_STR(test, http_module.name, "http.route");
    CHECK_EQ_U64(test, http_module.state_bytes, 0);
    CHECK_EQ_U64(test, http_module.selector_count, 0);
    CHECK_EQ_U64(test, http_module.scratch_bytes, HTTP_ROUTE_ANSWER_BYTES);
    CHECK_EQ_U64(test, http_module.handler_count, 2);
    CHECK_EQ_U64(test, http_module.read_count, 2);
    CHECK_EQ_STR(test, http_module.reads[0].selector, "endpoints.table");
    CHECK_EQ_U64(test, http_module.reads[0].bytes, ENDPOINTS_STATE_BYTES);
    CHECK_EQ_STR(test, http_module.reads[1].selector, "declare.table");
    CHECK_EQ_U64(test, http_module.reads[1].bytes, sizeof(declare_table));
    CHECK_EQ_U64(test, http_module.handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, http_module.handlers[1].emits[0].most, 1);
}

CTEST_SUITE("http_record",
            {"the_send_record_is_the_whole_answer_in_one_last_part",
             t_the_send_record_is_the_whole_answer_in_one_last_part},
            {"the_answer_carries_the_request_conn_whatever_it_is", t_the_answer_carries_the_request_conn_whatever_it_is},
            {"the_answer_is_caused_by_the_request_at_its_time", t_the_answer_is_caused_by_the_request_at_its_time},
            {"a_whole_step_answers_a_refusal_once", t_a_whole_step_answers_a_refusal_once},
            {"a_whole_step_of_a_served_request_has_no_output", t_a_whole_step_of_a_served_request_has_no_output},
            {"stored_verbs_out_of_range_are_405_on_a_known_path", t_stored_verbs_out_of_range_are_405_on_a_known_path},
            {"stored_fields_it_does_not_read_change_nothing", t_stored_fields_it_does_not_read_change_nothing},
            {"stored_refusal_fields_it_does_not_read_change_nothing",
             t_stored_refusal_fields_it_does_not_read_change_nothing},
            {"the_module_is_http_route_with_no_state", t_the_module_is_http_route_with_no_state})
