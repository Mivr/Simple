#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

enum {
    POST_BIT = 1 << (HTTPROUTE_POST - 1),
    GET_BIT = 1 << (HTTPROUTE_GET - 1),
    HEAD_BIT = 1 << (HTTPROUTE_HEAD - 1),
    DELETE_BIT = 1 << (HTTPROUTE_DELETE - 1),
    OTHER_BIT = 1 << (HTTPROUTE_OTHER - 1)
};

static const httproute_row two_rows[] = {
    {{"/mcp", 4}, POST_BIT, 1, {0}},
    {{"/status", 7}, GET_BIT | HEAD_BIT, 1, {0}},
};
static const httproute_table two_table = {two_rows, 2, {0}};

static httproute_rc matched(const httproute_table *table, const char *path, uint8_t verb, uint16_t *row) {
    return httproute_match(table, core_str_from_cstr(path), verb, row);
}

static void t_a_path_held_by_one_row_is_served_by_that_row(ctest_t *test) {
    uint16_t row = 9;
    CHECK_EQ_I64(test, matched(&two_table, "/mcp", HTTPROUTE_POST, &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 0);
    CHECK_EQ_I64(test, matched(&two_table, "/status", HTTPROUTE_GET, &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 1);
    CHECK_EQ_I64(test, matched(&two_table, "/status", HTTPROUTE_HEAD, &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 1);
}

static void t_a_method_the_row_does_not_take_is_no_verb_with_that_row(ctest_t *test) {
    uint16_t row = 9;
    CHECK_EQ_I64(test, matched(&two_table, "/status", HTTPROUTE_POST, &row), HTTPROUTE_NO_VERB);
    CHECK_EQ_U64(test, row, 1);
    CHECK_EQ_I64(test, matched(&two_table, "/mcp", HTTPROUTE_GET, &row), HTTPROUTE_NO_VERB);
    CHECK_EQ_U64(test, row, 0);
    CHECK(test, routekit_is(routekit_written(405, two_rows[1].verbs),
                            "HTTP/1.1 405 Method Not Allowed\r\nAllow: GET, HEAD\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
}

static void t_a_path_no_row_holds_is_no_path_and_no_row(ctest_t *test) {
    uint16_t row = 9;
    CHECK_EQ_I64(test, matched(&two_table, "/other", HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, row, UINT16_MAX);
    CHECK_EQ_I64(test, matched(&two_table, "", HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
}

static void t_the_path_is_compared_byte_for_byte(ctest_t *test) {
    static const char *const near[] = {"/MCP", "/mcp/", "mcp", "/mc", "/mcpx", "/%6dcp", "/mcp%2F", "//mcp", "/mcp?a=1", "/mcp#x"};
    for (size_t index = 0; index < sizeof near / sizeof near[0]; index++) {
        CHECK_EQ_I64(test, matched(&two_table, near[index], HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
    }
    CHECK_EQ_I64(test, httproute_match(&two_table, (core_str_t){"/mcpx", 4}, HTTPROUTE_POST, NULL), HTTPROUTE_SERVE);
    CHECK_EQ_I64(test, httproute_match(&two_table, (core_str_t){"/mcp\0", 5}, HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
}

static void t_an_unreadable_path_matches_no_row(ctest_t *test) {
    CHECK_EQ_I64(test, httproute_match(&two_table, (core_str_t){NULL, 4}, HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
}

static void t_a_method_code_outside_post_to_patch_is_never_served(ctest_t *test) {
    static const httproute_row every_bit[] = {{{"/any", 4}, 0xFF, 1, {0}}};
    static const httproute_table every = {every_bit, 1, {0}};
    static const uint8_t outside[] = {0, HTTPROUTE_OTHER, 9, 200, 255};
    for (size_t index = 0; index < sizeof outside / sizeof outside[0]; index++) {
        CHECK_EQ_I64(test, matched(&every, "/any", outside[index], NULL), HTTPROUTE_NO_VERB);
    }
    for (uint8_t verb = HTTPROUTE_POST; verb <= HTTPROUTE_PATCH; verb++) {
        CHECK_EQ_I64(test, matched(&every, "/any", verb, NULL), HTTPROUTE_SERVE);
    }
}

static void t_an_empty_or_unreadable_row_path_holds_nothing(ctest_t *test) {
    static const httproute_row odd[] = {{{NULL, 0}, POST_BIT, 1, {0}}, {{"", 0}, POST_BIT, 1, {0}}, {{NULL, 4}, POST_BIT, 1, {0}}};
    static const httproute_table odd_table = {odd, 3, {0}};
    CHECK_EQ_I64(test, matched(&odd_table, "", HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, matched(&odd_table, "/mcp", HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
}

static void t_the_first_row_holding_a_path_wins(ctest_t *test) {
    static const httproute_row twice[] = {{{"/mcp", 4}, GET_BIT, 1, {0}}, {{"/mcp", 4}, POST_BIT, 1, {0}}};
    static const httproute_table twice_table = {twice, 2, {0}};
    uint16_t row = 9;
    CHECK_EQ_I64(test, matched(&twice_table, "/mcp", HTTPROUTE_POST, &row), HTTPROUTE_NO_VERB);
    CHECK_EQ_U64(test, row, 0);
}

static void t_a_table_without_rows_holds_no_path(ctest_t *test) {
    httproute_table empty = {two_rows, 0, {0}};
    httproute_table missing = {NULL, 3, {0}};
    uint16_t row = 9;
    CHECK_EQ_I64(test, matched(&empty, "/mcp", HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, row, UINT16_MAX);
    CHECK_EQ_I64(test, matched(&missing, "/mcp", HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, matched(NULL, "/mcp", HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
}

static void t_the_count_bounds_the_rows_read(ctest_t *test) {
    httproute_table first_only = {two_rows, 1, {0}};
    CHECK_EQ_I64(test, matched(&first_only, "/status", HTTPROUTE_GET, NULL), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, matched(&first_only, "/mcp", HTTPROUTE_POST, NULL), HTTPROUTE_SERVE);
}

static void t_the_other_bit_of_a_row_serves_nothing(ctest_t *test) {
    static const httproute_row other_only[] = {{{"/odd", 4}, OTHER_BIT | DELETE_BIT, 1, {0}}};
    static const httproute_table other_table = {other_only, 1, {0}};
    CHECK_EQ_I64(test, matched(&other_table, "/odd", HTTPROUTE_OTHER, NULL), HTTPROUTE_NO_VERB);
    CHECK_EQ_I64(test, matched(&other_table, "/odd", HTTPROUTE_DELETE, NULL), HTTPROUTE_SERVE);
}

static void t_the_section_example_of_two_rows(ctest_t *test) {
    routekit_rules rules = {NULL, 0, &two_table};
    CHECK_EQ_U64(test, routekit_decide(&rules, routekit_request("POST", "/mcp", "")), ROUTEKIT_SERVED);
    CHECK_EQ_U64(test, routekit_decide(&rules, routekit_request("GET", "/status?full=1", "")), ROUTEKIT_SERVED);
    CHECK_EQ_U64(test, routekit_last_row(), 1);
    CHECK_EQ_U64(test, routekit_decide(&rules, routekit_request("DELETE", "/status", "")), 405);
    CHECK_EQ_U64(test, routekit_decide(&rules, routekit_request("GET", "/other", "")), 404);
}

CTEST_SUITE("httproute_match",
            {"a_path_held_by_one_row_is_served_by_that_row", t_a_path_held_by_one_row_is_served_by_that_row},
            {"a_method_the_row_does_not_take_is_no_verb_with_that_row", t_a_method_the_row_does_not_take_is_no_verb_with_that_row},
            {"a_path_no_row_holds_is_no_path_and_no_row", t_a_path_no_row_holds_is_no_path_and_no_row},
            {"the_path_is_compared_byte_for_byte", t_the_path_is_compared_byte_for_byte},
            {"an_unreadable_path_matches_no_row", t_an_unreadable_path_matches_no_row},
            {"a_method_code_outside_post_to_patch_is_never_served", t_a_method_code_outside_post_to_patch_is_never_served},
            {"an_empty_or_unreadable_row_path_holds_nothing", t_an_empty_or_unreadable_row_path_holds_nothing},
            {"the_first_row_holding_a_path_wins", t_the_first_row_holding_a_path_wins},
            {"a_table_without_rows_holds_no_path", t_a_table_without_rows_holds_no_path},
            {"the_count_bounds_the_rows_read", t_the_count_bounds_the_rows_read},
            {"the_other_bit_of_a_row_serves_nothing", t_the_other_bit_of_a_row_serves_nothing},
            {"the_section_example_of_two_rows", t_the_section_example_of_two_rows})
