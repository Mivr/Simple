#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/tests/http_answers.h"
#include "lib/mod/http/tests/http_bench.h"

static bool received_answers(const char *path, uint8_t verb, const char *bytes) {
    http_received event = http_bench_receipt();
    http_bench_request request = http_bench_ask(path, verb);
    if (http_bench_receive(&event, &request) != EVTEST_OK) return false;
    return bytes == NULL ? http_bench_silent() : http_bench_answers(http_bench_conn, bytes);
}

static bool refused_answers(const char *path, uint8_t verb, const char *bytes) {
    http_refused event = http_bench_refusal(HTTP_REFUSED_ENDPOINT, 0);
    http_bench_request request = http_bench_ask(path, verb);
    return http_bench_refuse(&event, &request) == EVTEST_OK && http_bench_answers(http_bench_conn, bytes);
}

static bool open_with_count(uint8_t count) {
    if (!http_bench_open()) return false;
    http_bench_mcp_table();
    http_bench_scene()->rows.endpoint_count = count;
    return http_bench_preset();
}

static void t_a_count_one_past_the_cap_makes_every_path_404(ctest_t *test) {
    CHECK(test, open_with_count(ENDPOINTS_ROWS_MAX + 1));
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
    CHECK(test, refused_answers("/mcp", 2, http_answer_404));
}

static void t_a_count_of_255_makes_every_path_404(ctest_t *test) {
    CHECK(test, open_with_count(UINT8_MAX));
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
    CHECK(test, refused_answers("/mcp", 2, http_answer_404));
}

static void t_a_count_at_the_cap_reads_the_eighth_row(ctest_t *test) {
    char path[] = "/row0";
    CHECK(test, http_bench_open());
    for (uint8_t index = 0; index < ENDPOINTS_ROWS_MAX; index++) {
        path[4] = (char)('0' + index);
        http_bench_add_row(index, path, HTTP_BENCH_GET);
    }
    http_bench_add_row(ENDPOINTS_ROWS_MAX - 1, "/mcp", 0x7F);
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 7, NULL));
    CHECK(test, received_answers("/mcp", 8, http_answer_405_every));
    CHECK(test, received_answers("/row6", 2, NULL));
    CHECK(test, refused_answers("/row0", 1, "HTTP/1.1 405 Method Not Allowed\r\nAllow: GET\r\n"
                                            "Content-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_a_row_path_one_past_the_cap_makes_the_table_unreadable(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    http_bench_add_row(1, "/status", HTTP_BENCH_GET);
    http_bench_scene()->rows.endpoints[1].path_bytes = ENDPOINTS_PATH_MAX + 1;
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
    CHECK(test, refused_answers("/mcp", 2, http_answer_404));
}

static void t_a_row_path_of_255_bytes_makes_the_table_unreadable(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    http_bench_scene()->rows.endpoints[0].path_bytes = UINT8_MAX;
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
}

static void t_a_damaged_row_past_the_count_is_never_read(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    memset(&http_bench_scene()->rows.endpoints[1], 0xFF, sizeof(endpoints_endpoint) * (ENDPOINTS_ROWS_MAX - 1));
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, NULL));
}

static void t_a_row_path_at_the_cap_still_matches(ctest_t *test) {
    char path[ENDPOINTS_PATH_MAX + 1];
    memset(path, 'a', ENDPOINTS_PATH_MAX);
    path[0] = '/';
    path[ENDPOINTS_PATH_MAX] = '\0';
    CHECK(test, http_bench_open());
    http_bench_add_row(0, path, HTTP_BENCH_POST);
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers(path, 1, NULL));
    path[ENDPOINTS_PATH_MAX - 1] = 'b';
    CHECK(test, received_answers(path, 1, http_answer_404));
}

static void t_an_empty_table_is_404_for_every_request(ctest_t *test) {
    CHECK(test, open_with_count(0));
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
    CHECK(test, refused_answers("/mcp", 2, http_answer_404));
    CHECK(test, refused_answers("", 1, http_answer_404));
}

static void t_a_table_of_one_serves_its_row(ctest_t *test) {
    CHECK(test, open_with_count(1));
    CHECK(test, received_answers("/mcp", 1, NULL));
    CHECK(test, refused_answers("/mcp", 3, http_answer_405_post));
}

static void t_a_row_not_accepted_holds_no_path(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    http_bench_add_row(1, "/status", HTTP_BENCH_GET);
    http_bench_scene()->rows.endpoints[0].accepted = 0;
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
    CHECK(test, received_answers("/status", 2, NULL));
}

static void t_bytes_of_a_row_past_its_length_never_match(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    memcpy(http_bench_scene()->rows.endpoints[0].path, "/mcpx", 5);
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcpx", 1, http_answer_404));
    CHECK(test, received_answers("/mcp", 1, NULL));
}

static void t_a_row_without_methods_answers_405_without_allow(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_add_row(0, "/mcp", 0);
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, http_answer_405_bare));
}

static void t_the_bit_of_code_eight_is_never_listed_or_served(ctest_t *test) {
    CHECK(test, http_bench_open());
    http_bench_add_row(0, "/mcp", 0x81);
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 8, http_answer_405_post));
    CHECK(test, received_answers("/mcp", 1, NULL));
}

static void t_a_zeroed_own_and_damaged_other_parts_change_nothing(ctest_t *test) {
    endpoints_state *scene;
    CHECK(test, http_bench_open());
    http_bench_mcp_table();
    scene = http_bench_scene();
    memset(&scene->own, 0, sizeof scene->own);
    memset(scene->rows.reserved, 0xFF, sizeof scene->rows.reserved);
    for (uint32_t row = 0; row < ENDPOINTS_ROWS_MAX; row++) memset(scene->endpoint_hash[row], 0xFF, sizeof scene->endpoint_hash[row]);
    memset(&scene->menu, 0xFF, sizeof scene->menu);
    memset(&scene->texts, 0xFF, sizeof scene->texts);
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, NULL));
    CHECK(test, received_answers("/other", 1, http_answer_404));
    CHECK(test, refused_answers("/mcp", 2, http_answer_405_post));
}

static void t_a_preset_after_a_preset_is_what_is_read(ctest_t *test) {
    CHECK(test, open_with_count(1));
    CHECK(test, received_answers("/mcp", 1, NULL));
    http_bench_scene()->rows.endpoint_count = 0;
    CHECK(test, http_bench_preset());
    CHECK(test, received_answers("/mcp", 1, http_answer_404));
}

CTEST_SUITE("http_table",
            {"a_count_one_past_the_cap_makes_every_path_404", t_a_count_one_past_the_cap_makes_every_path_404},
            {"a_count_of_255_makes_every_path_404", t_a_count_of_255_makes_every_path_404},
            {"a_count_at_the_cap_reads_the_eighth_row", t_a_count_at_the_cap_reads_the_eighth_row},
            {"a_row_path_one_past_the_cap_makes_the_table_unreadable",
             t_a_row_path_one_past_the_cap_makes_the_table_unreadable},
            {"a_row_path_of_255_bytes_makes_the_table_unreadable", t_a_row_path_of_255_bytes_makes_the_table_unreadable},
            {"a_damaged_row_past_the_count_is_never_read", t_a_damaged_row_past_the_count_is_never_read},
            {"a_row_path_at_the_cap_still_matches", t_a_row_path_at_the_cap_still_matches},
            {"an_empty_table_is_404_for_every_request", t_an_empty_table_is_404_for_every_request},
            {"a_table_of_one_serves_its_row", t_a_table_of_one_serves_its_row},
            {"a_row_not_accepted_holds_no_path", t_a_row_not_accepted_holds_no_path},
            {"bytes_of_a_row_past_its_length_never_match", t_bytes_of_a_row_past_its_length_never_match},
            {"a_row_without_methods_answers_405_without_allow", t_a_row_without_methods_answers_405_without_allow},
            {"the_bit_of_code_eight_is_never_listed_or_served", t_the_bit_of_code_eight_is_never_listed_or_served},
            {"a_zeroed_own_and_damaged_other_parts_change_nothing", t_a_zeroed_own_and_damaged_other_parts_change_nothing},
            {"a_preset_after_a_preset_is_what_is_read", t_a_preset_after_a_preset_is_what_is_read})
