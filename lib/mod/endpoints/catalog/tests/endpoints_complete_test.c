#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/endpoints/catalog/endpoints_complete.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/view/declare/declare.h"

static const call_address front_address = {.system = 4, .slot = 1};
static const call_address venue_address = {.system = 1, .slot = 2};

static const declare_endpoint front_endpoints[] = {{.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1}};
static const declare_server front_server = {.name = "sample", .version = "1.0.0", .instructions = "Ask the lamps.",
                                            .has_directory = 1};
static const declare_tool front_tools[] = {
    {.name = "list_alarms", .title = "List alarms", .description = "Lists the alarms.", .schema = "{}",
     .annotations = DECLARE_READ_ONLY}};
static const declare_family front_families[] = {
    {.name = "lamps", .title = "Lamps", .summary = "The lamps of the hall.", .order = 0},
    {.name = "alarms", .title = "Alarms", .summary = "Alarms the hall raised.", .order = 1}};
static const declare_family changed_families[] = {
    {.name = "lamps", .title = "Lamps", .summary = "The lamps of the hall, renamed.", .order = 0},
    {.name = "alarms", .title = "Alarms", .summary = "Alarms the hall raised.", .order = 1}};
static const declare_action front_actions[] = {
    {.family = "lamps", .name = "list", .summary = "Lists lamps.", .tool = "list_lamps"},
    {.family = "lamps", .name = "switch", .summary = "Switches a lamp.", .tool = "switch_lamp"},
    {.family = "alarms", .name = "list", .summary = "Lists alarms.", .tool = "list_alarms"}};
static const declare_tool venue_tools[] = {
    {.name = "list_lamps", .title = "List lamps", .description = "Lists the lamps.", .schema = "{}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "switch_lamp", .title = "Switch a lamp", .description = "Switches one lamp.", .schema = "{}",
     .annotations = DECLARE_IDEMPOTENT}};

static const declare_table front_table = {.tools = front_tools, .families = front_families, .actions = front_actions,
                                          .server = &front_server, .endpoints = front_endpoints, .tool_count = 1,
                                          .family_count = 2, .action_count = 3, .endpoint_count = 1};
static const declare_table venue_table = {.tools = venue_tools, .tool_count = 2};

static endpoints_state state;
static unsigned char wire[DECLARE_WIRE_MAX];

static void reset(void) {
    memset(&state, 0, sizeof state);
    state.own = front_address;
}

static uint8_t declare_one(const declare_table *table, call_address address, uint8_t row_kind, uint16_t row) {
    declare_row event;
    endpoints_decision decision;
    endpoints_input input = {.row = &event, .tail = wire};
    declare_ref ref = {.row_kind = row_kind, .row = row};
    memset(&event, 0, sizeof event);
    event.address = address;
    event.row_kind = row_kind;
    event.row = row;
    event.wire_bytes = declare_wire_write(table, ref, wire, sizeof wire);
    declare_wire_hash(wire, event.wire_bytes, event.hash);
    input.tail_bytes = event.wire_bytes;
    if (event.wire_bytes == 0u || !endpoints_decide(&state, &input, &decision)) return 0;
    endpoints_apply(&state, &decision);
    return decision.verdict;
}

static bool declare_kind(const declare_table *table, call_address address, uint8_t row_kind, uint16_t count) {
    bool accepted = true;
    for (uint16_t row = 0; row < count; row++) {
        accepted = declare_one(table, address, row_kind, row) == ENDPOINTS_ACCEPTED && accepted;
    }
    return accepted;
}

static bool declare_front_but(uint8_t skipped_kind) {
    static const uint8_t kinds[] = {DECLARE_ENDPOINT, DECLARE_SERVER, DECLARE_TOOL, DECLARE_FAMILY, DECLARE_ACTION};
    static const uint16_t counts[] = {1, 1, 1, 2, 3};
    bool accepted = true;
    for (uint32_t index = 0; index < sizeof kinds; index++) {
        if (kinds[index] == skipped_kind) continue;
        accepted = declare_kind(&front_table, front_address, kinds[index], counts[index]) && accepted;
    }
    return accepted;
}

static bool declare_everything(void) {
    reset();
    return declare_front_but(0) && declare_kind(&venue_table, venue_address, DECLARE_TOOL, 2);
}

static void t_a_table_wholly_accepted_is_complete(ctest_t *test) {
    CHECK(test, declare_everything());
    CHECK(test, endpoints_complete(&state, &front_table));
}

static void t_nothing_to_read_is_never_complete(ctest_t *test) {
    CHECK(test, declare_everything());
    CHECK(test, !endpoints_complete(NULL, &front_table));
    CHECK(test, !endpoints_complete(&state, NULL));
}

static void t_an_empty_table_owes_nothing(ctest_t *test) {
    static const declare_table empty = {0};
    reset();
    CHECK(test, endpoints_complete(&state, &empty));
}

static void t_a_missing_endpoint_row_is_incomplete(ctest_t *test) {
    reset();
    CHECK(test, declare_front_but(DECLARE_ENDPOINT) && declare_kind(&venue_table, venue_address, DECLARE_TOOL, 2));
    CHECK(test, !endpoints_complete(&state, &front_table));
}

static void t_a_missing_server_row_is_incomplete(ctest_t *test) {
    reset();
    CHECK(test, declare_front_but(DECLARE_SERVER) && declare_kind(&venue_table, venue_address, DECLARE_TOOL, 2));
    CHECK(test, !endpoints_complete(&state, &front_table));
}

static void t_a_missing_family_row_is_incomplete(ctest_t *test) {
    reset();
    CHECK(test, declare_front_but(DECLARE_FAMILY) && declare_kind(&venue_table, venue_address, DECLARE_TOOL, 2));
    CHECK(test, !endpoints_complete(&state, &front_table));
}

static void t_a_missing_action_row_is_incomplete(ctest_t *test) {
    reset();
    CHECK(test, declare_front_but(DECLARE_ACTION) && declare_kind(&venue_table, venue_address, DECLARE_TOOL, 2));
    CHECK(test, !endpoints_complete(&state, &front_table));
}

static void t_an_action_whose_tool_row_has_not_come_is_incomplete(ctest_t *test) {
    reset();
    CHECK(test, declare_front_but(0));
    CHECK(test, declare_one(&venue_table, venue_address, DECLARE_TOOL, 0) == ENDPOINTS_ACCEPTED);
    CHECK(test, !endpoints_complete(&state, &front_table));
    CHECK(test, declare_one(&venue_table, venue_address, DECLARE_TOOL, 1) == ENDPOINTS_ACCEPTED);
    CHECK(test, endpoints_complete(&state, &front_table));
}

static void t_an_own_tool_row_with_old_content_is_incomplete(ctest_t *test) {
    static const declare_tool old_tools[] = {
        {.name = "list_alarms", .title = "List alarms", .description = "Lists the alarms, oldest first.", .schema = "{}",
         .annotations = DECLARE_READ_ONLY}};
    static const declare_table old_table = {.tools = old_tools, .tool_count = 1};
    reset();
    CHECK(test, declare_front_but(DECLARE_TOOL) && declare_kind(&venue_table, venue_address, DECLARE_TOOL, 2));
    CHECK(test, declare_one(&old_table, front_address, DECLARE_TOOL, 0) == ENDPOINTS_ACCEPTED);
    CHECK(test, !endpoints_complete(&state, &front_table));
    CHECK(test, declare_one(&front_table, front_address, DECLARE_TOOL, 0) == ENDPOINTS_ACCEPTED);
    CHECK(test, endpoints_complete(&state, &front_table));
}

static void t_a_changed_row_closes_the_gate_until_it_is_accepted(ctest_t *test) {
    declare_table upgraded = front_table;
    upgraded.families = changed_families;
    CHECK(test, declare_everything());
    CHECK(test, endpoints_complete(&state, &front_table));
    CHECK(test, !endpoints_complete(&state, &upgraded));
    CHECK(test, declare_one(&upgraded, front_address, DECLARE_FAMILY, 0) == ENDPOINTS_ACCEPTED);
    CHECK(test, endpoints_complete(&state, &upgraded));
    CHECK(test, !endpoints_complete(&state, &front_table));
}

static void t_a_retired_row_is_complete_once_retired(ctest_t *test) {
    static const declare_action retired_actions[] = {
        {.family = "lamps", .name = "list", .summary = "Lists lamps.", .tool = "list_lamps"},
        {.family = "lamps", .name = "switch", .summary = "Switches a lamp.", .tool = "switch_lamp"},
        {.family = "alarms", .name = "", .summary = "", .tool = ""}};
    declare_table retired = front_table;
    retired.actions = retired_actions;
    CHECK(test, declare_everything());
    CHECK(test, !endpoints_complete(&state, &retired));
    CHECK(test, declare_one(&retired, front_address, DECLARE_ACTION, 2) == ENDPOINTS_ACCEPTED);
    CHECK(test, endpoints_complete(&state, &retired));
}

static void t_spans_past_the_texts_are_never_read(ctest_t *test) {
    CHECK(test, declare_everything());
    state.menu.families[0].summary.start = ENDPOINTS_TEXT_MAX;
    CHECK(test, !endpoints_complete(&state, &front_table));
    CHECK(test, declare_everything());
    state.texts.used = ENDPOINTS_TEXT_MAX + 1u;
    CHECK(test, !endpoints_complete(&state, &front_table));
    CHECK(test, declare_everything());
    state.rows.endpoint_count = 0;
    CHECK(test, !endpoints_complete(&state, &front_table));
    CHECK(test, declare_everything());
    state.rows.endpoints[0].path_bytes = 200;
    CHECK(test, !endpoints_complete(&state, &front_table));
}

static void t_counts_past_the_caps_are_never_complete(ctest_t *test) {
    declare_table wide = front_table;
    CHECK(test, declare_everything());
    wide.endpoint_count = ENDPOINTS_ROWS_MAX + 1u;
    CHECK(test, !endpoints_complete(&state, &wide));
    wide = front_table;
    wide.families = NULL;
    wide.family_count = UINT16_MAX;
    CHECK(test, endpoints_complete(&state, &wide));
}

CTEST_SUITE("endpoints_complete",
            {"a_table_wholly_accepted_is_complete", t_a_table_wholly_accepted_is_complete},
            {"nothing_to_read_is_never_complete", t_nothing_to_read_is_never_complete},
            {"an_empty_table_owes_nothing", t_an_empty_table_owes_nothing},
            {"a_missing_endpoint_row_is_incomplete", t_a_missing_endpoint_row_is_incomplete},
            {"a_missing_server_row_is_incomplete", t_a_missing_server_row_is_incomplete},
            {"a_missing_family_row_is_incomplete", t_a_missing_family_row_is_incomplete},
            {"a_missing_action_row_is_incomplete", t_a_missing_action_row_is_incomplete},
            {"an_action_whose_tool_row_has_not_come_is_incomplete", t_an_action_whose_tool_row_has_not_come_is_incomplete},
            {"an_own_tool_row_with_old_content_is_incomplete", t_an_own_tool_row_with_old_content_is_incomplete},
            {"a_changed_row_closes_the_gate_until_it_is_accepted", t_a_changed_row_closes_the_gate_until_it_is_accepted},
            {"a_retired_row_is_complete_once_retired", t_a_retired_row_is_complete_once_retired},
            {"spans_past_the_texts_are_never_read", t_spans_past_the_texts_are_never_read},
            {"counts_past_the_caps_are_never_complete", t_counts_past_the_caps_are_never_complete})
