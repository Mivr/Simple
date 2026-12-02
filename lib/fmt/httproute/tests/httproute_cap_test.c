#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

enum { PAST_CAP = 9, POST_BIT = 1 << (HTTPROUTE_POST - 1) };

static const httproute_row nine_rows[PAST_CAP] = {
    {{"/r0", 3}, POST_BIT, 1, {0}}, {{"/r1", 3}, POST_BIT, 1, {0}}, {{"/r2", 3}, POST_BIT, 1, {0}},
    {{"/r3", 3}, POST_BIT, 1, {0}}, {{"/r4", 3}, POST_BIT, 1, {0}}, {{"/r5", 3}, POST_BIT, 1, {0}},
    {{"/r6", 3}, POST_BIT, 1, {0}}, {{"/r7", 3}, POST_BIT, 1, {0}}, {{"/r8", 3}, POST_BIT, 1, {0}},
};

static const core_str_t nine_origins[PAST_CAP] = {
    {"https://o0.example", 18}, {"https://o1.example", 18}, {"https://o2.example", 18},
    {"https://o3.example", 18}, {"https://o4.example", 18}, {"https://o5.example", 18},
    {"https://o6.example", 18}, {"https://o7.example", 18}, {"https://o8.example", 18},
};

static const char path_64[] = "/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char path_65[] = "/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static httproute_rc matched(uint16_t count, const char *path, uint16_t *row) {
    httproute_table table = {nine_rows, count, {0}};
    return httproute_match(&table, core_str_from_cstr(path), HTTPROUTE_POST, row);
}

static bool allowed(const core_str_t *origins, uint8_t count, core_str_t origin) {
    return httproute_origin(origins, count, origin);
}

static void t_the_caps_are_eight_rows_eight_origins_and_sixty_four_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, HTTPROUTE_ROWS_MAX, 8);
    CHECK_EQ_U64(test, HTTPROUTE_ORIGINS_MAX, 8);
    CHECK_EQ_U64(test, HTTPROUTE_PATH_MAX, 64);
    CHECK_EQ_U64(test, sizeof path_64 - 1u, HTTPROUTE_PATH_MAX);
    CHECK_EQ_U64(test, sizeof path_65 - 1u, HTTPROUTE_PATH_MAX + 1);
}

static void t_a_table_of_eight_rows_is_read_to_its_last_row(ctest_t *test) {
    uint16_t row = 0;
    CHECK_EQ_I64(test, matched(HTTPROUTE_ROWS_MAX, "/r7", &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 7);
    CHECK_EQ_I64(test, matched(HTTPROUTE_ROWS_MAX, "/r0", &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 0);
    CHECK_EQ_I64(test, matched(HTTPROUTE_ROWS_MAX, "/r8", &row), HTTPROUTE_NO_PATH);
}

static void t_a_table_of_more_than_eight_rows_holds_no_path(ctest_t *test) {
    static const uint16_t counts[] = {PAST_CAP, 10, 255, 256, UINT16_MAX};
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        uint16_t row = 0;
        CHECK_EQ_I64(test, matched(counts[index], "/r0", &row), HTTPROUTE_NO_PATH);
        CHECK_EQ_U64(test, row, UINT16_MAX);
        CHECK_EQ_I64(test, matched(counts[index], "/r8", NULL), HTTPROUTE_NO_PATH);
    }
}

static void t_a_table_far_past_the_cap_without_rows_holds_no_path(ctest_t *test) {
    httproute_table missing = {NULL, UINT16_MAX, {0}};
    httproute_table nine = {NULL, PAST_CAP, {0}};
    uint16_t row = 0;
    CHECK_EQ_I64(test, httproute_match(&missing, core_str_from_cstr("/r0"), HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, row, UINT16_MAX);
    CHECK_EQ_I64(test, httproute_match(&nine, core_str_from_cstr("/r0"), HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
}

static void t_a_row_path_of_sixty_four_bytes_is_held(ctest_t *test) {
    httproute_row rows[] = {{core_str_from_cstr(path_64), POST_BIT, 1, {0}}};
    httproute_table table = {rows, 1, {0}};
    uint16_t row = 9;
    CHECK_EQ_I64(test, httproute_match(&table, core_str_from_cstr(path_64), HTTPROUTE_POST, &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 0);
    CHECK_EQ_I64(test, httproute_match(&table, core_str_from_cstr(path_64), HTTPROUTE_GET, &row), HTTPROUTE_NO_VERB);
}

static void t_a_row_path_longer_than_sixty_four_bytes_holds_no_path(ctest_t *test) {
    httproute_row rows[] = {{core_str_from_cstr(path_65), POST_BIT, 1, {0}}, {{"/mcp", 4}, POST_BIT, 1, {0}}};
    httproute_table table = {rows, 2, {0}};
    uint16_t row = 9;
    CHECK_EQ_I64(test, httproute_match(&table, core_str_from_cstr(path_65), HTTPROUTE_POST, &row), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, row, UINT16_MAX);
    CHECK_EQ_I64(test, httproute_match(&table, core_str_from_cstr(path_65), HTTPROUTE_GET, NULL), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, httproute_match(&table, core_str_from_cstr("/mcp"), HTTPROUTE_POST, &row), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, row, 1);
}

static void t_a_row_path_far_past_the_cap_is_never_read(ctest_t *test) {
    httproute_row rows[] = {{{NULL, SIZE_MAX}, POST_BIT, 1, {0}}, {{"/x", SIZE_MAX}, POST_BIT, 1, {0}}};
    httproute_table table = {rows, 2, {0}};
    CHECK_EQ_I64(test, httproute_match(&table, (core_str_t){"/x", SIZE_MAX}, HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, httproute_match(&table, core_str_from_cstr("/x"), HTTPROUTE_POST, NULL), HTTPROUTE_NO_PATH);
}

static void t_eight_origins_are_read_to_the_last(ctest_t *test) {
    CHECK(test, allowed(nine_origins, HTTPROUTE_ORIGINS_MAX, nine_origins[7]));
    CHECK(test, allowed(nine_origins, HTTPROUTE_ORIGINS_MAX, nine_origins[0]));
    CHECK(test, allowed(nine_origins, HTTPROUTE_ORIGINS_MAX, (core_str_t){NULL, 0}));
    CHECK(test, !allowed(nine_origins, HTTPROUTE_ORIGINS_MAX, nine_origins[8]));
}

static void t_more_than_eight_origins_refuse_every_origin(ctest_t *test) {
    static const uint8_t counts[] = {PAST_CAP, 10, 128, UINT8_MAX};
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        CHECK(test, !allowed(nine_origins, counts[index], nine_origins[0]));
        CHECK(test, !allowed(nine_origins, counts[index], nine_origins[8]));
        CHECK(test, !allowed(nine_origins, counts[index], (core_str_t){NULL, 0}));
        CHECK(test, !allowed(NULL, counts[index], nine_origins[0]));
        CHECK(test, !allowed(NULL, counts[index], (core_str_t){NULL, 0}));
    }
}

static void t_a_table_past_the_cap_answers_404_and_origins_past_it_403(ctest_t *test) {
    httproute_table nine = {nine_rows, PAST_CAP, {0}};
    httproute_table eight = {nine_rows, HTTPROUTE_ROWS_MAX, {0}};
    routekit_rules past_rows = {NULL, 0, &nine};
    routekit_rules past_origins = {nine_origins, PAST_CAP, &eight};
    routekit_rules at_caps = {nine_origins, HTTPROUTE_ORIGINS_MAX, &eight};
    CHECK_EQ_U64(test, routekit_decide(&past_rows, routekit_request("POST", "/r0", "")), 404);
    CHECK_EQ_U64(test, routekit_decide(&past_rows, routekit_request("GET", "/r0", "")), 404);
    CHECK_EQ_U64(test, routekit_decide(&past_origins, routekit_request("POST", "/r0", "")), 403);
    CHECK_EQ_U64(test, routekit_decide(&at_caps, routekit_request("POST", "/r7", "Origin: https://o7.example\r\n")), ROUTEKIT_SERVED);
    CHECK_EQ_U64(test, routekit_decide(&at_caps, routekit_request("GET", "/r7", "")), 405);
}

CTEST_SUITE("httproute_cap",
            {"the_caps_are_eight_rows_eight_origins_and_sixty_four_bytes", t_the_caps_are_eight_rows_eight_origins_and_sixty_four_bytes},
            {"a_table_of_eight_rows_is_read_to_its_last_row", t_a_table_of_eight_rows_is_read_to_its_last_row},
            {"a_table_of_more_than_eight_rows_holds_no_path", t_a_table_of_more_than_eight_rows_holds_no_path},
            {"a_table_far_past_the_cap_without_rows_holds_no_path", t_a_table_far_past_the_cap_without_rows_holds_no_path},
            {"a_row_path_of_sixty_four_bytes_is_held", t_a_row_path_of_sixty_four_bytes_is_held},
            {"a_row_path_longer_than_sixty_four_bytes_holds_no_path", t_a_row_path_longer_than_sixty_four_bytes_holds_no_path},
            {"a_row_path_far_past_the_cap_is_never_read", t_a_row_path_far_past_the_cap_is_never_read},
            {"eight_origins_are_read_to_the_last", t_eight_origins_are_read_to_the_last},
            {"more_than_eight_origins_refuse_every_origin", t_more_than_eight_origins_refuse_every_origin},
            {"a_table_past_the_cap_answers_404_and_origins_past_it_403", t_a_table_past_the_cap_answers_404_and_origins_past_it_403})
