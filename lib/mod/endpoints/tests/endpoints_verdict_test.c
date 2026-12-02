#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

static bench_record record;
static endpoints_state before;

static const declare_tool lamp = {.name = "switch_lamp", .title = "Switch a lamp", .description = "Turns a lamp on.",
                                  .schema = "{\"type\":\"object\"}", .annotations = DECLARE_IDEMPOTENT};
static const declare_tool other_lamp = {.name = "switch_lamp", .title = "Another lamp", .description = "Same name.",
                                        .schema = "{}"};
static const declare_family garden = {.name = "garden", .title = "Garden", .summary = "Plants and lamps.", .order = 2};
static const declare_action water = {.family = "garden", .name = "water", .summary = "Waters.", .tool = "water_plants"};
static const declare_action retire_action = {.family = "", .name = "", .summary = "", .tool = ""};
static const declare_action toolless = {.family = "garden", .name = "dig", .summary = "Digs.", .tool = ""};
static const declare_server server = {.name = "shed", .version = "1.0.0", .instructions = "Ask nicely.",
                                      .service_email = "reader@example.org", .service_name = "Reader", .has_directory = 1};
static const declare_endpoint mcp_path = {.path = "/mcp", .verbs = 1, .serve = 1};

static void keep_before(void) {
    memcpy(&before, endpoints_bench_state(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(&before, endpoints_bench_state(), sizeof before) == 0;
}

static void t_a_tool_from_another_system_is_accepted_into_slot_zero(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK(test, rows_tool(&record, rows_address(2, 1), 4, &lamp));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    state = endpoints_bench_state();
    CHECK_EQ_U64(test, state->menu.tool_count, 1);
    CHECK_EQ_U64(test, state->menu.generation, 1);
    CHECK_EQ_U64(test, state->menu.tools[0].accepted, 1);
    CHECK_EQ_U64(test, state->menu.tools[0].address.system, 2);
    CHECK_EQ_U64(test, state->menu.tools[0].row, 4);
    CHECK_EQ_U64(test, state->menu.tools[0].annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, state->texts.used, 11 + 13 + 16 + 17);
    CHECK_EQ_U64(test, state->menu.list_bytes, 17);
    CHECK_EQ_MEM(test, state->texts.bytes, 11, "switch_lamp", 11);
    CHECK_EQ_STR(test, endpoints_bench_digest(state), "d40ae7358b4a5d24f7957c19b2568918");
}

static void t_a_family_from_another_address_is_not_front(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, 0, &garden));
    record.row.address = rows_address(2, 1);
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_NOT_FRONT);
    CHECK(test, unchanged());
}

static void t_a_family_row_from_another_address_changes_nothing(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, 0, &garden));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    keep_before();
    record.row.address = rows_address(BENCH_FRONT_SYSTEM, 2);
    CHECK(test, twin_send(&record) == ENDPOINTS_NOT_FRONT);
    record.row.address = rows_address(1, BENCH_FRONT_SLOT);
    CHECK(test, twin_send(&record) == ENDPOINTS_NOT_FRONT);
    CHECK(test, unchanged());
    CHECK_EQ_STR(test, endpoints_bench_digest(&before), "d98ad183f81df1d989a8653deaa2785a");
}

static void t_a_server_row_other_than_zero_is_a_second_server(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_server(&record, 1, &server));
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_SECOND_SERVER);
    CHECK(test, unchanged());
    CHECK(test, rows_server(&record, 0, &server));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.server.has_directory, 1);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.server.accepted, 1);
}

static void t_a_tool_name_held_at_another_address_is_taken(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    keep_before();
    CHECK(test, rows_tool(&record, rows_address(1, 3), 0, &other_lamp));
    CHECK(test, twin_send(&record) == ENDPOINTS_NAME_TAKEN);
    CHECK(test, unchanged());
    CHECK_EQ_STR(test, endpoints_bench_digest(&before), "710c3562f9c0423193acad283dc370a3");
}

static void t_a_family_row_of_twenty_four_is_full(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, ENDPOINTS_FAMILIES_MAX, &garden));
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_FULL);
    CHECK(test, unchanged());
}

static void t_a_hash_that_is_not_the_wire_hash_is_malformed(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    record.row.hash[31] ^= 1u;
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_MALFORMED);
    CHECK(test, unchanged());
}

static void t_a_wire_shorter_than_its_header_is_malformed(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    record.row.wire_bytes = 15;
    rows_rehash(&record);
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_MALFORMED);
    record.row.wire_bytes = 0;
    rows_rehash(&record);
    CHECK(test, twin_send(&record) == ENDPOINTS_MALFORMED);
    CHECK(test, unchanged());
}

static void t_an_action_without_its_tool_is_malformed(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_action(&record, 2, &toolless));
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_MALFORMED);
    CHECK(test, unchanged());
}

static void t_the_same_row_twice_is_accepted_once_and_then_unchanged(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_action(&record, 2, &water));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    keep_before();
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    CHECK(test, unchanged());
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.action_count, 1);
}

static void t_a_retired_action_keeps_its_slot_without_strings(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK(test, rows_action(&record, 2, &water));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    CHECK(test, rows_action(&record, 2, &retire_action));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    state = endpoints_bench_state();
    CHECK_EQ_U64(test, state->menu.actions[2].accepted, 1);
    CHECK_EQ_U64(test, state->menu.actions[2].name.bytes, 0);
    CHECK_EQ_U64(test, state->menu.action_count, 1);
    CHECK_EQ_U64(test, state->texts.used, 0);
    CHECK_EQ_U64(test, state->menu.list_bytes, 0);
}

static void t_an_endpoint_row_is_accepted_into_the_rows_part(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK(test, rows_endpoint(&record, 0, &mcp_path));
    CHECK(test, twin_send(&record) == ENDPOINTS_ACCEPTED);
    state = endpoints_bench_state();
    CHECK_EQ_U64(test, state->rows.endpoint_count, 1);
    CHECK_EQ_MEM(test, state->rows.endpoints[0].path, 4, "/mcp", 4);
    CHECK_EQ_U64(test, state->rows.endpoints[0].verbs, 1);
    CHECK_EQ_MEM(test, state->endpoint_hash[0], ENDPOINTS_HASH_BYTES, record.row.hash, DECLARE_HASH_BYTES);
    CHECK_EQ_U64(test, state->texts.used, 0);
    CHECK_EQ_STR(test, endpoints_bench_digest(state), "f08de66ef4ff6def08f8129ec5a738ae");
}

CTEST_SUITE("endpoints_verdict",
            {"a_tool_from_another_system_is_accepted_into_slot_zero", t_a_tool_from_another_system_is_accepted_into_slot_zero},
            {"a_family_from_another_address_is_not_front", t_a_family_from_another_address_is_not_front},
            {"a_family_row_from_another_address_changes_nothing", t_a_family_row_from_another_address_changes_nothing},
            {"a_server_row_other_than_zero_is_a_second_server", t_a_server_row_other_than_zero_is_a_second_server},
            {"a_tool_name_held_at_another_address_is_taken", t_a_tool_name_held_at_another_address_is_taken},
            {"a_family_row_of_twenty_four_is_full", t_a_family_row_of_twenty_four_is_full},
            {"a_hash_that_is_not_the_wire_hash_is_malformed", t_a_hash_that_is_not_the_wire_hash_is_malformed},
            {"a_wire_shorter_than_its_header_is_malformed", t_a_wire_shorter_than_its_header_is_malformed},
            {"an_action_without_its_tool_is_malformed", t_an_action_without_its_tool_is_malformed},
            {"the_same_row_twice_is_accepted_once_then_unchanged", t_the_same_row_twice_is_accepted_once_and_then_unchanged},
            {"a_retired_action_keeps_its_slot_without_strings", t_a_retired_action_keeps_its_slot_without_strings},
            {"an_endpoint_row_is_accepted_into_the_rows_part", t_an_endpoint_row_is_accepted_into_the_rows_part})
