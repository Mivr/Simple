#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static endpoints_rows rows;
static httproute_row space[ENDPOINTS_ROWS_MAX];
static httproute_table table;

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static void endpoint_set(uint8_t index, const char *path, uint8_t verbs) {
    endpoints_endpoint *endpoint = &rows.endpoints[index];
    size_t length = strlen(path);
    memcpy(endpoint->path, path, length);
    endpoint->path_bytes = (uint8_t)length;
    endpoint->verbs = verbs;
    endpoint->serve = ENDPOINTS_SERVE_MCP;
    endpoint->accepted = 1;
}

static void t_empty_state_gives_an_empty_table_that_matches_nothing(ctest_t *test) {
    uint16_t found = 0;
    memset(&rows, 0, sizeof rows);
    CHECK(test, endpoints_route_table(&rows, space, &table));
    CHECK_EQ_U64(test, table.count, 0);
    CHECK_EQ_I64(test, httproute_match(&table, text_of("/mcp"), HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, found, UINT16_MAX);
}

static void t_one_row_gives_a_table_that_serves_and_refuses_as_the_row_says(ctest_t *test) {
    uint16_t found = UINT16_MAX;
    memset(&rows, 0, sizeof rows);
    endpoint_set(0, "/mcp", 1 << (HTTPROUTE_POST - 1));
    rows.endpoint_count = 1;
    CHECK(test, endpoints_route_table(&rows, space, &table));
    CHECK_EQ_U64(test, table.count, 1);
    CHECK(test, table.rows == space);
    CHECK_EQ_I64(test, httproute_match(&table, text_of("/mcp"), HTTPROUTE_POST, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 0);
    CHECK_EQ_I64(test, httproute_match(&table, text_of("/mcp"), HTTPROUTE_GET, &found), HTTPROUTE_NO_VERB);
    CHECK_EQ_I64(test, httproute_match(&table, text_of("/other"), HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, table.rows[0].serve, ENDPOINTS_SERVE_MCP);
}

static void t_largest_number_of_rows_gives_every_row_in_order(ctest_t *test) {
    char path[8] = "/a0";
    memset(&rows, 0, sizeof rows);
    for (uint8_t index = 0; index < ENDPOINTS_ROWS_MAX; index++) {
        path[2] = (char)('0' + index);
        endpoint_set(index, path, 1 << (HTTPROUTE_GET - 1));
    }
    rows.endpoint_count = ENDPOINTS_ROWS_MAX;
    CHECK(test, endpoints_route_table(&rows, space, &table));
    CHECK_EQ_U64(test, table.count, ENDPOINTS_ROWS_MAX);
    for (uint16_t index = 0; index < ENDPOINTS_ROWS_MAX; index++) {
        uint16_t found = UINT16_MAX;
        path[2] = (char)('0' + index);
        CHECK_EQ_I64(test, httproute_match(&table, text_of(path), HTTPROUTE_GET, &found), HTTPROUTE_SERVE);
        CHECK_EQ_U64(test, found, index);
    }
}

static void t_more_rows_than_the_largest_number_are_refused(ctest_t *test) {
    table = (httproute_table){0};
    memset(&rows, 0, sizeof rows);
    rows.endpoint_count = ENDPOINTS_ROWS_MAX + 1;
    CHECK(test, !endpoints_route_table(&rows, space, &table));
    CHECK(test, table.rows == NULL);
}

static void t_path_bytes_above_the_path_maximum_are_refused_in_any_used_row(ctest_t *test) {
    table = (httproute_table){0};
    memset(&rows, 0, sizeof rows);
    endpoint_set(0, "/mcp", 1);
    endpoint_set(1, "/second", 1);
    rows.endpoint_count = 2;
    rows.endpoints[1].path_bytes = ENDPOINTS_PATH_MAX + 1;
    CHECK(test, !endpoints_route_table(&rows, space, &table));
    CHECK(test, table.rows == NULL);
    rows.endpoints[1].path_bytes = ENDPOINTS_PATH_MAX;
    CHECK(test, endpoints_route_table(&rows, space, &table));
    rows.endpoint_count = 1;
    rows.endpoints[1].path_bytes = 255;
    CHECK(test, endpoints_route_table(&rows, space, &table));
}

static void t_row_not_accepted_keeps_its_index_and_never_matches(ctest_t *test) {
    uint16_t found = 0;
    memset(&rows, 0, sizeof rows);
    endpoint_set(0, "/gone", 1);
    rows.endpoints[0].accepted = 0;
    endpoint_set(1, "/mcp", 1);
    rows.endpoint_count = 2;
    CHECK(test, endpoints_route_table(&rows, space, &table));
    CHECK_EQ_U64(test, table.count, 2);
    CHECK_EQ_I64(test, httproute_match(&table, text_of("/gone"), HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, httproute_match(&table, text_of(""), HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, httproute_match(&table, text_of("/mcp"), HTTPROUTE_POST, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 1);
}

static void t_null_arguments_are_refused(ctest_t *test) {
    memset(&rows, 0, sizeof rows);
    CHECK(test, !endpoints_route_table(NULL, space, &table));
    CHECK(test, !endpoints_route_table(&rows, NULL, &table));
    CHECK(test, !endpoints_route_table(&rows, space, NULL));
}

CTEST_SUITE("endpoints_route",
            {"empty_state_gives_an_empty_table", t_empty_state_gives_an_empty_table_that_matches_nothing},
            {"one_row_serves_and_refuses_as_the_row_says", t_one_row_gives_a_table_that_serves_and_refuses_as_the_row_says},
            {"largest_number_of_rows_gives_every_row_in_order", t_largest_number_of_rows_gives_every_row_in_order},
            {"more_rows_than_the_largest_number_are_refused", t_more_rows_than_the_largest_number_are_refused},
            {"path_bytes_above_the_maximum_are_refused", t_path_bytes_above_the_path_maximum_are_refused_in_any_used_row},
            {"row_not_accepted_keeps_its_index_and_never_matches", t_row_not_accepted_keeps_its_index_and_never_matches},
            {"null_arguments_are_refused", t_null_arguments_are_refused})
