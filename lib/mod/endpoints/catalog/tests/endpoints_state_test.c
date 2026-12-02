#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static void t_endpoint_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_endpoint), 72);
    CHECK_EQ_U64(test, offsetof(endpoints_endpoint, path), 0);
    CHECK_EQ_U64(test, sizeof(((endpoints_endpoint *)0)->path), 64);
    CHECK_EQ_U64(test, offsetof(endpoints_endpoint, path_bytes), 64);
    CHECK_EQ_U64(test, offsetof(endpoints_endpoint, verbs), 65);
    CHECK_EQ_U64(test, offsetof(endpoints_endpoint, serve), 66);
    CHECK_EQ_U64(test, offsetof(endpoints_endpoint, accepted), 67);
    CHECK_EQ_U64(test, offsetof(endpoints_endpoint, reserved), 68);
}

static void t_endpoint_fills_its_size_with_no_implicit_padding(ctest_t *test) {
    size_t sum = ENDPOINTS_PATH_MAX + 4 * sizeof(uint8_t) + sizeof(uint32_t);
    CHECK_EQ_U64(test, sum, sizeof(endpoints_endpoint));
    CHECK_EQ_U64(test, ENDPOINTS_ENDPOINT_RESERVED_BYTES, sizeof(((endpoints_endpoint *)0)->reserved));
}

static void t_rows_size_and_offsets_are_the_chosen_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_rows), 584);
    CHECK_EQ_U64(test, offsetof(endpoints_rows, endpoint_count), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_rows, reserved), 1);
    CHECK_EQ_U64(test, sizeof(((endpoints_rows *)0)->reserved), 7);
    CHECK_EQ_U64(test, offsetof(endpoints_rows, endpoints), 8);
    CHECK_EQ_U64(test, sizeof(((endpoints_rows *)0)->endpoints) / sizeof(endpoints_endpoint), 8);
}

static void t_rows_fill_their_size_with_no_implicit_padding(ctest_t *test) {
    size_t sum = sizeof(uint8_t) + ENDPOINTS_ROWS_RESERVED_BYTES + ENDPOINTS_ROWS_MAX * sizeof(endpoints_endpoint);
    CHECK_EQ_U64(test, sum, sizeof(endpoints_rows));
}

static void t_zeroed_rows_are_the_empty_state(ctest_t *test) {
    endpoints_rows rows;
    memset(&rows, 0, sizeof rows);
    CHECK_EQ_U64(test, rows.endpoint_count, 0);
    CHECK_EQ_U64(test, rows.endpoints[0].path_bytes, 0);
    CHECK_EQ_U64(test, rows.endpoints[ENDPOINTS_ROWS_MAX - 1].accepted, 0);
}

static void t_constants_equal_the_plan(ctest_t *test) {
    CHECK_EQ_I64(test, ENDPOINTS_ENDPOINT_BYTES, 72);
    CHECK_EQ_I64(test, ENDPOINTS_ROWS_BYTES, 584);
    CHECK_EQ_I64(test, ENDPOINTS_SERVE_MCP, 1);
    CHECK_EQ_I64(test, ENDPOINTS_VERB_CODE_MAX, 7);
}

CTEST_SUITE("endpoints_state",
            {"endpoint_size_and_offsets_equal_the_plan", t_endpoint_size_and_offsets_equal_the_plan},
            {"endpoint_fills_its_size_with_no_implicit_padding", t_endpoint_fills_its_size_with_no_implicit_padding},
            {"rows_size_and_offsets_are_the_chosen_layout", t_rows_size_and_offsets_are_the_chosen_layout},
            {"rows_fill_their_size_with_no_implicit_padding", t_rows_fill_their_size_with_no_implicit_padding},
            {"zeroed_rows_are_the_empty_state", t_zeroed_rows_are_the_empty_state},
            {"state_constants_equal_the_plan", t_constants_equal_the_plan})
