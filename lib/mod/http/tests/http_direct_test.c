#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_direct.h"

static endpoints_state direct_table;
static unsigned char edge_tail[4];
static http_direct_book book;

static http_direct_scene mcp_scene(void) {
    http_direct_scene scene = {.table = &direct_table, .read_bytes = sizeof direct_table, .tail = edge_tail,
                               .tail_bytes = sizeof edge_tail, .time_us = 1000};
    memset(&direct_table, 0, sizeof direct_table);
    memcpy(direct_table.rows.endpoints[0].path, "/mcp", 4);
    direct_table.rows.endpoints[0].path_bytes = 4;
    direct_table.rows.endpoints[0].verbs = 1;
    direct_table.rows.endpoints[0].serve = ENDPOINTS_SERVE_MCP;
    direct_table.rows.endpoints[0].accepted = 1;
    direct_table.rows.endpoint_count = 1;
    memcpy(edge_tail, "/mcp", 4);
    memset(&book, 0, sizeof book);
    book.scratch_bytes = sizeof(http_route_scratch);
    return scene;
}

static http_received receipt(uint16_t path_bytes, uint8_t verb) {
    http_received event;
    memset(&event, 0, sizeof event);
    event.conn = UINT64_MAX;
    event.path_bytes = path_bytes;
    event.verb = verb;
    return event;
}

static void t_a_served_request_reserves_nothing(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(4, 1);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    CHECK_EQ_U64(test, book.commits, 0);
    CHECK_EQ_U64(test, book.scratches, 0);
}

static void t_an_answer_is_one_reserve_and_one_commit(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(4, 2);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_405_post));
}

static void t_a_table_the_view_cannot_give_is_503_with_retry_after(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(4, 1);
    scene.read_bytes = sizeof direct_table - 1;
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_503_retry));
    scene = mcp_scene();
    scene.table = NULL;
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_503_retry));
}

static void t_a_path_longer_than_the_tail_reads_no_byte_past_it(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(5, 1);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_404));
    scene = mcp_scene();
    event = receipt(UINT16_MAX, 1);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_404));
}

static void t_a_tail_without_bytes_is_an_empty_path(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(4, 1);
    scene.tail = NULL;
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_404));
}

static void t_a_path_read_to_the_end_of_the_tail_still_matches(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(4, 1);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    event = receipt(4, 3);
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK(test, http_direct_sent(&book, UINT64_MAX, http_answer_405_post));
}

static void t_without_scratch_nothing_is_sent(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_received event = receipt(4, 2);
    book.no_scratch = true;
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK_EQ_U64(test, book.scratches, 1);
    CHECK_EQ_U64(test, book.reserves, 0);
    scene = mcp_scene();
    book.scratch_bytes = sizeof(http_route_scratch) - 1;
    http_direct_run(&scene, HTTP_DIRECT_RECEIVED, &event, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_refused_reserve_commits_nothing(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_refused event;
    memset(&event, 0, sizeof event);
    event.reason = HTTP_REFUSED_FORGED;
    book.refuse = true;
    http_direct_run(&scene, HTTP_DIRECT_REFUSED, &event, &book);
    CHECK_EQ_U64(test, book.reserves, 1);
    CHECK_EQ_U64(test, book.commits, 0);
}

static void t_the_reserved_kind_is_the_send_slot(ctest_t *test) {
    http_direct_scene scene = mcp_scene();
    http_refused event;
    memset(&event, 0, sizeof event);
    event.reason = HTTP_REFUSED_ORIGIN;
    event.conn = 1;
    http_direct_run(&scene, HTTP_DIRECT_REFUSED, &event, &book);
    CHECK_EQ_U64(test, book.reserved_kind, 14u * 4096u + 2u);
    CHECK(test, http_direct_sent(&book, 1, http_answer_403));
}

CTEST_SUITE("http_direct",
            {"a_served_request_reserves_nothing", t_a_served_request_reserves_nothing},
            {"an_answer_is_one_reserve_and_one_commit", t_an_answer_is_one_reserve_and_one_commit},
            {"a_table_the_view_cannot_give_is_503_with_retry_after", t_a_table_the_view_cannot_give_is_503_with_retry_after},
            {"a_path_longer_than_the_tail_reads_no_byte_past_it", t_a_path_longer_than_the_tail_reads_no_byte_past_it},
            {"a_tail_without_bytes_is_an_empty_path", t_a_tail_without_bytes_is_an_empty_path},
            {"a_path_read_to_the_end_of_the_tail_still_matches", t_a_path_read_to_the_end_of_the_tail_still_matches},
            {"without_scratch_nothing_is_sent", t_without_scratch_nothing_is_sent},
            {"a_refused_reserve_commits_nothing", t_a_refused_reserve_commits_nothing},
            {"the_reserved_kind_is_the_send_slot", t_the_reserved_kind_is_the_send_slot})
