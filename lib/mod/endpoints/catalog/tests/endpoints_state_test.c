#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static endpoints_state state;
static endpoints_menu menu;
static endpoints_texts texts;

static bool all_zero(const void *object, size_t bytes) {
    const uint8_t *cursor = object;
    for (size_t index = 0; index < bytes; index++) {
        if (cursor[index] != 0) {
            return false;
        }
    }
    return true;
}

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

static void t_text_reference_is_an_offset_and_a_length(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_text), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_text, start), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_text, bytes), 4);
    CHECK_EQ_U64(test, sizeof(((endpoints_text *)0)->start), 4);
    CHECK_EQ_U64(test, sizeof(((endpoints_text *)0)->bytes), 4);
}

static void t_tool_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_tool), 72);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, name), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, title), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, description), 16);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, schema), 24);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, hash), 32);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, address), 64);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, row), 68);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, annotations), 70);
    CHECK_EQ_U64(test, offsetof(endpoints_tool, accepted), 71);
}

static void t_family_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_family), 64);
    CHECK_EQ_U64(test, offsetof(endpoints_family, name), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_family, title), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_family, summary), 16);
    CHECK_EQ_U64(test, offsetof(endpoints_family, hash), 24);
    CHECK_EQ_U64(test, offsetof(endpoints_family, row), 56);
    CHECK_EQ_U64(test, offsetof(endpoints_family, order), 58);
    CHECK_EQ_U64(test, offsetof(endpoints_family, accepted), 60);
    CHECK_EQ_U64(test, offsetof(endpoints_family, reserved), 61);
    CHECK_EQ_U64(test, sizeof(((endpoints_family *)0)->reserved), 3);
}

static void t_action_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_action), 72);
    CHECK_EQ_U64(test, offsetof(endpoints_action, family), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_action, name), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_action, summary), 16);
    CHECK_EQ_U64(test, offsetof(endpoints_action, tool), 24);
    CHECK_EQ_U64(test, offsetof(endpoints_action, hash), 32);
    CHECK_EQ_U64(test, offsetof(endpoints_action, row), 64);
    CHECK_EQ_U64(test, offsetof(endpoints_action, accepted), 66);
    CHECK_EQ_U64(test, offsetof(endpoints_action, reserved), 67);
    CHECK_EQ_U64(test, sizeof(((endpoints_action *)0)->reserved), 5);
}

static void t_server_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_server), 80);
    CHECK_EQ_U64(test, offsetof(endpoints_server, name), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_server, version), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_server, instructions), 16);
    CHECK_EQ_U64(test, offsetof(endpoints_server, service_email), 24);
    CHECK_EQ_U64(test, offsetof(endpoints_server, service_name), 32);
    CHECK_EQ_U64(test, offsetof(endpoints_server, hash), 40);
    CHECK_EQ_U64(test, offsetof(endpoints_server, has_directory), 72);
    CHECK_EQ_U64(test, offsetof(endpoints_server, accepted), 73);
    CHECK_EQ_U64(test, offsetof(endpoints_server, reserved), 74);
    CHECK_EQ_U64(test, sizeof(((endpoints_server *)0)->reserved), 6);
}

static void t_menu_parts_sit_at_0_16_96_11616_and_13152(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_menu), 26976);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, generation), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, list_bytes), 4);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, tool_count), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, family_count), 10);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, action_count), 12);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, ignored), 14);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, server), 16);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, tools), 96);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, families), 11616);
    CHECK_EQ_U64(test, offsetof(endpoints_menu, actions), 13152);
}

static void t_menu_arrays_hold_the_capped_row_counts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(menu.tools) / sizeof(menu.tools[0]), 160);
    CHECK_EQ_U64(test, sizeof(menu.families) / sizeof(menu.families[0]), 24);
    CHECK_EQ_U64(test, sizeof(menu.actions) / sizeof(menu.actions[0]), 192);
    CHECK_EQ_I64(test, ENDPOINTS_TOOLS_MAX, 160);
    CHECK_EQ_I64(test, ENDPOINTS_FAMILIES_MAX, 24);
    CHECK_EQ_I64(test, ENDPOINTS_ACTIONS_MAX, 192);
    CHECK_EQ_I64(test, ENDPOINTS_ACTIONS_MAX - 1, DECLARE_ROW_MAX);
}

static void t_menu_fills_its_size_with_no_implicit_padding(ctest_t *test) {
    size_t head = 2 * sizeof(uint32_t) + 4 * sizeof(uint16_t);
    size_t sum = head + sizeof(endpoints_server) + ENDPOINTS_TOOLS_MAX * sizeof(endpoints_tool);
    sum += ENDPOINTS_FAMILIES_MAX * sizeof(endpoints_family) + ENDPOINTS_ACTIONS_MAX * sizeof(endpoints_action);
    CHECK_EQ_U64(test, sum, sizeof(endpoints_menu));
}

static void t_rows_fill_their_size_with_no_implicit_padding_each(ctest_t *test) {
    size_t tool = 4 * sizeof(endpoints_text) + ENDPOINTS_HASH_BYTES + sizeof(call_address) + sizeof(uint16_t) + 2;
    size_t family = 3 * sizeof(endpoints_text) + ENDPOINTS_HASH_BYTES + 2 * sizeof(uint16_t) + 1 + ENDPOINTS_FAMILY_RESERVED_BYTES;
    size_t action = 4 * sizeof(endpoints_text) + ENDPOINTS_HASH_BYTES + sizeof(uint16_t) + 1 + ENDPOINTS_ACTION_RESERVED_BYTES;
    size_t server = 5 * sizeof(endpoints_text) + ENDPOINTS_HASH_BYTES + 2 + ENDPOINTS_SERVER_RESERVED_BYTES;
    CHECK_EQ_U64(test, tool, sizeof(endpoints_tool));
    CHECK_EQ_U64(test, family, sizeof(endpoints_family));
    CHECK_EQ_U64(test, action, sizeof(endpoints_action));
    CHECK_EQ_U64(test, server, sizeof(endpoints_server));
}

static void t_texts_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_texts), 524296);
    CHECK_EQ_U64(test, offsetof(endpoints_texts, used), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_texts, reserved), 4);
    CHECK_EQ_U64(test, offsetof(endpoints_texts, bytes), 8);
    CHECK_EQ_U64(test, sizeof(texts.bytes), 524288);
    CHECK_EQ_U64(test, sizeof(texts.bytes), ENDPOINTS_TEXT_MAX);
    CHECK_EQ_U64(test, 2 * sizeof(uint32_t) + ENDPOINTS_TEXT_MAX, sizeof(endpoints_texts));
}

static void t_state_parts_sit_at_0_8_592_848_and_27824_each_8_aligned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_state), 552120);
    CHECK_EQ_U64(test, ENDPOINTS_STATE_BYTES, sizeof(endpoints_state));
    CHECK_EQ_U64(test, offsetof(endpoints_state, own), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_state, reserved), 4);
    CHECK_EQ_U64(test, offsetof(endpoints_state, rows), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_state, endpoint_hash), 592);
    CHECK_EQ_U64(test, offsetof(endpoints_state, menu), 848);
    CHECK_EQ_U64(test, offsetof(endpoints_state, texts), 27824);
    CHECK_EQ_U64(test, offsetof(endpoints_state, own) % 8, 0);
    CHECK_EQ_U64(test, offsetof(endpoints_state, rows) % 8, 0);
    CHECK_EQ_U64(test, offsetof(endpoints_state, endpoint_hash) % 8, 0);
    CHECK_EQ_U64(test, offsetof(endpoints_state, menu) % 8, 0);
    CHECK_EQ_U64(test, offsetof(endpoints_state, texts) % 8, 0);
}

static void t_state_fills_its_size_with_no_implicit_padding(ctest_t *test) {
    size_t own_and_reserved = sizeof(call_address) + sizeof(uint32_t);
    size_t hashes = ENDPOINTS_ROWS_MAX * ENDPOINTS_HASH_BYTES;
    size_t sum = own_and_reserved + sizeof(endpoints_rows) + hashes + sizeof(endpoints_menu) + sizeof(endpoints_texts);
    CHECK_EQ_U64(test, sizeof(call_address), 4);
    CHECK_EQ_U64(test, sizeof(state.endpoint_hash), hashes);
    CHECK_EQ_U64(test, sizeof(state.endpoint_hash), 256);
    CHECK_EQ_U64(test, sum, sizeof(endpoints_state));
}

static void t_state_parts_are_the_merged_part_types(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(state.rows), ENDPOINTS_ROWS_BYTES);
    CHECK_EQ_U64(test, sizeof(state.menu), ENDPOINTS_MENU_BYTES);
    CHECK_EQ_U64(test, sizeof(state.texts), ENDPOINTS_TEXTS_BYTES);
    CHECK_EQ_U64(test, offsetof(endpoints_state, rows) + ENDPOINTS_ROWS_BYTES, offsetof(endpoints_state, endpoint_hash));
    CHECK_EQ_U64(test, offsetof(endpoints_state, endpoint_hash) + sizeof(state.endpoint_hash), offsetof(endpoints_state, menu));
    CHECK_EQ_U64(test, offsetof(endpoints_state, menu) + ENDPOINTS_MENU_BYTES, offsetof(endpoints_state, texts));
}

static void t_zeroed_menu_is_the_empty_state(ctest_t *test) {
    memset(&menu, 0xff, sizeof menu);
    memset(&menu, 0, sizeof menu);
    CHECK(test, all_zero(&menu, sizeof menu));
    CHECK_EQ_U64(test, menu.generation, 0);
    CHECK_EQ_U64(test, menu.tool_count + menu.family_count + menu.action_count, 0);
    CHECK_EQ_U64(test, menu.server.accepted, 0);
    CHECK_EQ_U64(test, menu.server.name.bytes, 0);
    CHECK_EQ_U64(test, menu.tools[ENDPOINTS_TOOLS_MAX - 1].accepted, 0);
    CHECK_EQ_U64(test, menu.actions[ENDPOINTS_ACTIONS_MAX - 1].accepted, 0);
}

static void t_zeroed_texts_are_the_empty_store(ctest_t *test) {
    memset(&texts, 0xff, sizeof texts);
    memset(&texts, 0, sizeof texts);
    CHECK(test, all_zero(&texts, sizeof texts));
    CHECK_EQ_U64(test, texts.used, 0);
}

static void t_zeroed_state_is_empty_in_every_part_and_has_no_own_address(ctest_t *test) {
    memset(&state, 0xff, sizeof state);
    memset(&state, 0, sizeof state);
    CHECK(test, all_zero(&state, sizeof state));
    CHECK_EQ_U64(test, state.own.system, 0);
    CHECK_EQ_U64(test, state.own.slot, 0);
    CHECK_EQ_U64(test, state.reserved, 0);
    CHECK_EQ_U64(test, state.rows.endpoint_count, 0);
    CHECK_EQ_U64(test, state.endpoint_hash[ENDPOINTS_ROWS_MAX - 1][ENDPOINTS_HASH_BYTES - 1], 0);
    CHECK_EQ_U64(test, state.menu.generation, 0);
    CHECK_EQ_U64(test, state.texts.used, 0);
}

static void t_zero_own_address_lies_outside_every_valid_row_address(ctest_t *test) {
    memset(&state, 0, sizeof state);
    CHECK(test, state.own.system < 1 || state.own.system > CALL_SYSTEM_MAX);
    CHECK(test, state.own.slot < 1 || state.own.slot > CALL_SLOT_MAX);
}

static void t_text_reference_at_the_end_of_the_store_fits_its_cap(ctest_t *test) {
    endpoints_text last = {.start = ENDPOINTS_TEXT_MAX - ENDPOINTS_NAME_MAX, .bytes = ENDPOINTS_NAME_MAX};
    CHECK_EQ_U64(test, (uint64_t)last.start + last.bytes, ENDPOINTS_TEXT_MAX);
    CHECK_EQ_U64(test, (uint64_t)last.start + last.bytes, sizeof(texts.bytes));
}

static void t_string_caps_and_menu_constants_equal_the_plan(ctest_t *test) {
    CHECK_EQ_I64(test, ENDPOINTS_LIST_MAX, 98304);
    CHECK_EQ_I64(test, ENDPOINTS_NAME_MAX, 64);
    CHECK_EQ_I64(test, ENDPOINTS_TITLE_MAX, 128);
    CHECK_EQ_I64(test, ENDPOINTS_DESCRIPTION_MAX, 8192);
    CHECK_EQ_I64(test, ENDPOINTS_SCHEMA_MAX, 16384);
    CHECK_EQ_I64(test, ENDPOINTS_SUMMARY_MAX, 1024);
    CHECK_EQ_I64(test, ENDPOINTS_VERSION_MAX, 32);
    CHECK_EQ_I64(test, ENDPOINTS_INSTRUCTIONS_MAX, 8192);
    CHECK_EQ_I64(test, ENDPOINTS_EMAIL_MAX, 254);
    CHECK_EQ_I64(test, ENDPOINTS_SERVICE_MAX, 128);
}

static void t_a_full_tool_wire_stays_below_the_declare_wire_cap(ctest_t *test) {
    size_t wire = 16 + ENDPOINTS_NAME_MAX + ENDPOINTS_TITLE_MAX + ENDPOINTS_DESCRIPTION_MAX + ENDPOINTS_SCHEMA_MAX;
    CHECK_EQ_U64(test, wire, 24784);
    CHECK(test, wire < DECLARE_WIRE_MAX);
}

static void t_endpoint_caps_equal_the_route_library_caps(ctest_t *test) {
    CHECK_EQ_I64(test, ENDPOINTS_ROWS_MAX, HTTPROUTE_ROWS_MAX);
    CHECK_EQ_I64(test, ENDPOINTS_PATH_MAX, HTTPROUTE_PATH_MAX);
    CHECK_EQ_U64(test, sizeof(((endpoints_endpoint *)0)->path), HTTPROUTE_PATH_MAX);
}

static void t_new_size_constants_equal_the_plan(ctest_t *test) {
    CHECK_EQ_I64(test, ENDPOINTS_TEXT_BYTES, 8);
    CHECK_EQ_I64(test, ENDPOINTS_TOOL_BYTES, 72);
    CHECK_EQ_I64(test, ENDPOINTS_FAMILY_BYTES, 64);
    CHECK_EQ_I64(test, ENDPOINTS_ACTION_BYTES, 72);
    CHECK_EQ_I64(test, ENDPOINTS_SERVER_BYTES, 80);
    CHECK_EQ_I64(test, ENDPOINTS_MENU_BYTES, 26976);
    CHECK_EQ_I64(test, ENDPOINTS_TEXTS_BYTES, 524296);
}

CTEST_SUITE("endpoints_state",
            {"endpoint_size_and_offsets_equal_the_plan", t_endpoint_size_and_offsets_equal_the_plan},
            {"endpoint_fills_its_size_with_no_implicit_padding", t_endpoint_fills_its_size_with_no_implicit_padding},
            {"rows_size_and_offsets_are_the_chosen_layout", t_rows_size_and_offsets_are_the_chosen_layout},
            {"rows_fill_their_size_with_no_implicit_padding", t_rows_fill_their_size_with_no_implicit_padding},
            {"zeroed_rows_are_the_empty_state", t_zeroed_rows_are_the_empty_state},
            {"state_constants_equal_the_plan", t_constants_equal_the_plan},
            {"text_reference_is_an_offset_and_a_length", t_text_reference_is_an_offset_and_a_length},
            {"tool_size_and_offsets_equal_the_plan", t_tool_size_and_offsets_equal_the_plan},
            {"family_size_and_offsets_equal_the_plan", t_family_size_and_offsets_equal_the_plan},
            {"action_size_and_offsets_equal_the_plan", t_action_size_and_offsets_equal_the_plan},
            {"server_size_and_offsets_equal_the_plan", t_server_size_and_offsets_equal_the_plan},
            {"menu_parts_sit_at_0_16_96_11616_and_13152", t_menu_parts_sit_at_0_16_96_11616_and_13152},
            {"menu_arrays_hold_the_capped_row_counts", t_menu_arrays_hold_the_capped_row_counts},
            {"menu_fills_its_size_with_no_implicit_padding", t_menu_fills_its_size_with_no_implicit_padding},
            {"rows_fill_their_size_with_no_implicit_padding_each", t_rows_fill_their_size_with_no_implicit_padding_each},
            {"texts_size_and_offsets_equal_the_plan", t_texts_size_and_offsets_equal_the_plan},
            {"state_parts_sit_at_0_8_592_848_and_27824_each_8_aligned", t_state_parts_sit_at_0_8_592_848_and_27824_each_8_aligned},
            {"state_fills_its_size_with_no_implicit_padding", t_state_fills_its_size_with_no_implicit_padding},
            {"state_parts_are_the_merged_part_types", t_state_parts_are_the_merged_part_types},
            {"zeroed_menu_is_the_empty_state", t_zeroed_menu_is_the_empty_state},
            {"zeroed_texts_are_the_empty_store", t_zeroed_texts_are_the_empty_store},
            {"zeroed_state_is_empty_in_every_part_and_has_no_own_address", t_zeroed_state_is_empty_in_every_part_and_has_no_own_address},
            {"zero_own_address_lies_outside_every_valid_row_address", t_zero_own_address_lies_outside_every_valid_row_address},
            {"text_reference_at_the_end_of_the_store_fits_its_cap", t_text_reference_at_the_end_of_the_store_fits_its_cap},
            {"string_caps_and_menu_constants_equal_the_plan", t_string_caps_and_menu_constants_equal_the_plan},
            {"a_full_tool_wire_stays_below_the_declare_wire_cap", t_a_full_tool_wire_stays_below_the_declare_wire_cap},
            {"endpoint_caps_equal_the_route_library_caps", t_endpoint_caps_equal_the_route_library_caps},
            {"new_size_constants_equal_the_plan", t_new_size_constants_equal_the_plan})
