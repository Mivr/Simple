#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

enum { BODY_ROOM = MCPSERVE_BODY_BYTES, BODY_LARGEST = BODY_ROOM - 1, SMALL_SUMMARY = 1000, LENGTH_DIGITS = 10 };

static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/list\"}";
static const char length_name[] = "Content-Length: ";
static char summary[BODY_ROOM];
static char answer[BENCH_ANSWER_ROOM];

static bool open_with_summary(uint32_t bytes) {
    endpoints_state *table = mcpserve_bench_table();
    menu_default(table);
    memset(summary, 'a', sizeof summary);
    table->menu.families[1].summary = menu_put(table, summary, bytes);
    return bench_open_with(table);
}

static uint32_t content_length(uint32_t bytes) {
    uint32_t length = 0;
    for (uint32_t place = 0; place + sizeof length_name < bytes; place++) {
        if (memcmp(answer + place, length_name, sizeof length_name - 1u) != 0) continue;
        for (uint32_t digit = place + sizeof length_name - 1u; digit < bytes && answer[digit] >= '0' && answer[digit] <= '9';
             digit++) {
            length = length * LENGTH_DIGITS + (uint32_t)(answer[digit] - '0');
        }
        return length;
    }
    return 0;
}

static uint32_t list_body_bytes(ctest_t *test, uint32_t summary_bytes) {
    bench_http http = mcpserve_bench_call(111, "member@example.test", list_body);
    CHECK(test, open_with_summary(summary_bytes));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    return content_length(mcpserve_bench_answer(111, answer, sizeof answer));
}

static void check_parts(ctest_t *test, uint32_t parts) {
    bench_record record;
    http_send send;
    uint32_t offset = 0;
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), parts);
    for (uint32_t nth = 0; bench_nth(BENCH_SEND, nth, &record); nth++) {
        memcpy(&send, record.payload, sizeof send);
        CHECK_EQ_U64(test, send.offset, offset);
        CHECK_EQ_U64(test, send.last, nth + 1u == parts ? 1u : 0u);
        CHECK(test, send.bytes <= MCPSERVE_PART_BYTES);
        CHECK(test, send.last == 1u || send.bytes == MCPSERVE_PART_BYTES);
        offset += send.bytes;
        CHECK_EQ_U64(test, send.total, mcpserve_bench_answer(111, answer, sizeof answer));
    }
    CHECK_EQ_U64(test, offset, mcpserve_bench_answer(111, answer, sizeof answer));
}

static void t_the_largest_body_goes_in_five_parts(ctest_t *test) {
    uint32_t small = list_body_bytes(test, SMALL_SUMMARY);
    uint32_t exact = SMALL_SUMMARY + (BODY_LARGEST - small);
    CHECK(test, small > 0u && small < BODY_LARGEST);
    CHECK_EQ_U64(test, list_body_bytes(test, exact), BODY_LARGEST);
    check_parts(test, MCPSERVE_PARTS_MAX);
}

static void t_a_body_past_the_cap_is_a_bare_500(ctest_t *test) {
    static const char bare[] = "HTTP/1.1 500 Internal Server Error\r\n";
    uint32_t small = list_body_bytes(test, SMALL_SUMMARY);
    uint32_t bytes = 0;
    CHECK_EQ_U64(test, list_body_bytes(test, SMALL_SUMMARY + (BODY_LARGEST - small) + 1u), 0);
    bytes = mcpserve_bench_answer(111, answer, sizeof answer);
    CHECK(test, bytes > sizeof bare - 1u);
    CHECK_EQ_MEM(test, answer, sizeof bare - 1u, bare, sizeof bare - 1u);
    check_parts(test, 1);
}

static void t_a_middle_answer_goes_in_two_parts(ctest_t *test) {
    CHECK(test, list_body_bytes(test, MCPSERVE_PART_BYTES) > MCPSERVE_PART_BYTES);
    check_parts(test, 2);
}

CTEST_SUITE("mcpserve_parts", {"the_largest_body_goes_in_five_parts", t_the_largest_body_goes_in_five_parts},
            {"a_body_past_the_cap_is_a_bare_500", t_a_body_past_the_cap_is_a_bare_500},
            {"a_middle_answer_goes_in_two_parts", t_a_middle_answer_goes_in_two_parts})
