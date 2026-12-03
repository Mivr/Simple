#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

static bench_record record;

static const declare_family garden = {.name = "garden", .title = "Garden", .summary = "Plants.", .order = 1};
static const declare_family shed = {.name = "shed", .title = "Shed", .summary = "Tools.", .order = 2};
static const declare_server server = {.name = "shed", .version = "1.0.0", .instructions = "Ask."};
static const declare_endpoint mcp_path = {.path = "/mcp", .verbs = 1, .serve = 1};
static const declare_endpoint mcp_no_verbs = {.path = "/mcp", .verbs = 0, .serve = 1};
static const declare_tool spade = {.name = "dig_bed", .title = "Dig", .description = "Digs a bed.", .schema = "{}"};
static const declare_tool spade_twin = {.name = "dig_bed", .title = "Dig again", .description = "Same.", .schema = "{}"};

static void t_a_bad_hash_is_malformed_before_it_is_not_front(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, 0, &garden));
    record.row.address = rows_address(2, 1);
    record.row.hash[0] ^= 1u;
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_MALFORMED);
}

static void t_not_front_comes_before_a_second_server(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_server(&record, 3, &server));
    record.row.address = rows_address(2, 1);
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NOT_FRONT);
}

static void t_a_second_server_comes_before_an_unreadable_wire(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_server(&record, 1, &server));
    record.row.wire_bytes = 3;
    rows_rehash(&record);
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_SECOND_SERVER);
}

static void t_a_malformed_endpoint_comes_before_a_taken_path(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_endpoint(&record, 0, &mcp_path));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    CHECK(test, rows_endpoint(&record, 1, &mcp_no_verbs));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_MALFORMED);
    CHECK(test, rows_endpoint(&record, 1, &mcp_path));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NAME_TAKEN);
}

static void t_a_taken_name_comes_before_a_full_family_table(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, 3, &garden));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    CHECK(test, rows_family(&record, 30, &garden));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NAME_TAKEN);
    CHECK(test, rows_family(&record, 30, &shed));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_FULL);
}

static void t_a_replaced_tool_keeps_its_name_from_a_new_row(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &spade));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &spade_twin));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    CHECK(test, rows_tool(&record, rows_address(2, 1), 1, &spade_twin));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NAME_TAKEN);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.generation, 2);
}

static void t_an_out_of_range_row_is_answered_by_nothing(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, 0, &garden));
    record.row.row_kind = 9;
    record.row.hash[0] ^= 1u;
    CHECK_EQ_U64(test, twin_send(&record), TWIN_SILENT);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.ignored, 1);
}

static void t_the_own_address_decides_whatever_the_system_number_says(ctest_t *test) {
    CHECK(test, twin_open(endpoints_bench_front(), 7));
    CHECK(test, rows_family(&record, 0, &garden));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    record.row.address = rows_address(7, 1);
    rows_rehash(&record);
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NOT_FRONT);
}

static void t_a_zero_own_address_makes_every_front_kind_not_front(ctest_t *test) {
    CHECK(test, twin_open(rows_address(0, 0), BENCH_FRONT_SYSTEM));
    CHECK(test, rows_family(&record, 0, &garden));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NOT_FRONT);
    CHECK(test, rows_server(&record, 0, &server));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NOT_FRONT);
    CHECK(test, rows_endpoint(&record, 0, &mcp_path));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NOT_FRONT);
    CHECK(test, rows_tool(&record, endpoints_bench_front(), 0, &spade));
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.family_count, 0);
    CHECK_EQ_U64(test, endpoints_bench_state()->rows.endpoint_count, 0);
}

CTEST_SUITE("endpoints_order",
            {"a_bad_hash_is_malformed_before_it_is_not_front", t_a_bad_hash_is_malformed_before_it_is_not_front},
            {"not_front_comes_before_a_second_server", t_not_front_comes_before_a_second_server},
            {"a_second_server_comes_before_an_unreadable_wire", t_a_second_server_comes_before_an_unreadable_wire},
            {"a_malformed_endpoint_comes_before_a_taken_path", t_a_malformed_endpoint_comes_before_a_taken_path},
            {"a_taken_name_comes_before_a_full_family_table", t_a_taken_name_comes_before_a_full_family_table},
            {"a_replaced_tool_keeps_its_name_from_a_new_row", t_a_replaced_tool_keeps_its_name_from_a_new_row},
            {"an_out_of_range_row_is_answered_by_nothing", t_an_out_of_range_row_is_answered_by_nothing},
            {"the_own_address_decides_whatever_the_system_number_says",
             t_the_own_address_decides_whatever_the_system_number_says},
            {"a_zero_own_address_makes_every_front_kind_not_front", t_a_zero_own_address_makes_every_front_kind_not_front})
