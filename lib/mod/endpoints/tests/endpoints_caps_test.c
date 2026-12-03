#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

enum { NAME_BYTES = 4, TEXT_TOOLS = 62, TEXT_TOOL_TITLE = 128, LIST_TOOLS = 6 };

static bench_record record;

static void name_number(uint32_t number) {
    for (uint32_t place = 0; place < NAME_BYTES; place++) {
        record.wire[ROWS_HEADER_BYTES + NAME_BYTES - 1 - place] = (unsigned char)('a' + number % 26);
        number /= 26;
    }
    rows_rehash(&record);
}

static uint8_t send_filled(uint8_t row_kind, uint16_t row, const uint16_t *lengths) {
    record.row.address = row_kind == DECLARE_TOOL ? rows_address(2, 1) : endpoints_bench_front();
    record.row.row = row;
    rows_filled(&record, row_kind, lengths, 'a');
    return twin_send(&record);
}

static uint8_t send_numbered_tool(uint16_t row, const uint16_t *lengths, uint32_t number) {
    record.row.address = rows_address(2, 2);
    record.row.row = row;
    rows_filled(&record, DECLARE_TOOL, lengths, 'k');
    name_number(number);
    return twin_send(&record);
}

static void check_cap(ctest_t *test, uint8_t row_kind, uint8_t index, uint16_t cap) {
    uint16_t lengths[5] = {4, 0, 0, 0, 0};
    if (row_kind == DECLARE_ACTION) lengths[1] = lengths[3] = 4;
    lengths[index] = cap;
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_filled(row_kind, 0, lengths), ENDPOINTS_ACCEPTED);
    lengths[index] = (uint16_t)(cap + 1);
    CHECK_EQ_U64(test, send_filled(row_kind, 1, lengths), ENDPOINTS_MALFORMED);
}

static void t_tool_strings_at_their_caps_fit_and_one_past_is_malformed(ctest_t *test) {
    check_cap(test, DECLARE_TOOL, 0, ENDPOINTS_NAME_MAX);
    check_cap(test, DECLARE_TOOL, 1, ENDPOINTS_TITLE_MAX);
    check_cap(test, DECLARE_TOOL, 2, ENDPOINTS_DESCRIPTION_MAX);
    check_cap(test, DECLARE_TOOL, 3, ENDPOINTS_SCHEMA_MAX);
}

static void t_family_and_action_strings_at_their_caps_fit(ctest_t *test) {
    check_cap(test, DECLARE_FAMILY, 0, ENDPOINTS_NAME_MAX);
    check_cap(test, DECLARE_FAMILY, 1, ENDPOINTS_TITLE_MAX);
    check_cap(test, DECLARE_FAMILY, 2, ENDPOINTS_SUMMARY_MAX);
    check_cap(test, DECLARE_ACTION, 0, ENDPOINTS_NAME_MAX);
    check_cap(test, DECLARE_ACTION, 1, ENDPOINTS_NAME_MAX);
    check_cap(test, DECLARE_ACTION, 2, ENDPOINTS_SUMMARY_MAX);
    check_cap(test, DECLARE_ACTION, 3, ENDPOINTS_NAME_MAX);
}

static void t_server_strings_at_their_caps_fit_and_one_past_is_malformed(ctest_t *test) {
    static const uint16_t caps[5] = {ENDPOINTS_NAME_MAX, ENDPOINTS_VERSION_MAX, ENDPOINTS_INSTRUCTIONS_MAX,
                                     ENDPOINTS_EMAIL_MAX, ENDPOINTS_SERVICE_MAX};
    for (uint8_t index = 0; index < 5; index++) {
        uint16_t lengths[5] = {4, 0, 0, 0, 0};
        CHECK(test, twin_open_front());
        lengths[index] = caps[index];
        CHECK_EQ_U64(test, send_filled(DECLARE_SERVER, 0, lengths), ENDPOINTS_ACCEPTED);
        lengths[index] = (uint16_t)(caps[index] + 1);
        CHECK_EQ_U64(test, send_filled(DECLARE_SERVER, 0, lengths), ENDPOINTS_MALFORMED);
    }
}

static uint8_t send_path(uint16_t row, uint16_t length, char fill) {
    uint16_t lengths[5] = {length, 0, 0, 0, 0};
    record.row.address = endpoints_bench_front();
    record.row.row = row;
    rows_filled(&record, DECLARE_ENDPOINT, lengths, fill);
    record.wire[ROWS_HEADER_BYTES] = '/';
    record.wire[ROWS_VERBS_AT] = 1;
    record.wire[ROWS_SERVE_AT] = ENDPOINTS_SERVE_MCP;
    rows_rehash(&record);
    return twin_send(&record);
}

static void t_endpoint_paths_and_rows_fit_to_their_caps(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_path(0, ENDPOINTS_PATH_MAX, 'p'), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_path(1, ENDPOINTS_PATH_MAX + 1, 'q'), ENDPOINTS_MALFORMED);
    CHECK_EQ_U64(test, send_path(ENDPOINTS_ROWS_MAX - 1, 2, 'r'), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_path(ENDPOINTS_ROWS_MAX, 2, 's'), ENDPOINTS_FULL);
    CHECK_EQ_U64(test, endpoints_bench_state()->rows.endpoint_count, ENDPOINTS_ROWS_MAX);
}

static void t_one_hundred_sixty_tools_fit_and_the_next_is_full(ctest_t *test) {
    static const uint16_t lengths[5] = {NAME_BYTES, 1, 0, 2, 0};
    CHECK(test, twin_open_front());
    for (uint32_t number = 0; number < ENDPOINTS_TOOLS_MAX; number++) {
        CHECK_EQ_U64(test, send_numbered_tool((uint16_t)number, lengths, number), ENDPOINTS_ACCEPTED);
    }
    CHECK_EQ_U64(test, send_numbered_tool(ENDPOINTS_TOOLS_MAX, lengths, 999), ENDPOINTS_FULL);
    CHECK_EQ_U64(test, send_numbered_tool(7, lengths, 7), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_numbered_tool(7, lengths, 998), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.tool_count, ENDPOINTS_TOOLS_MAX);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.generation, ENDPOINTS_TOOLS_MAX + 1);
}

static void t_families_to_twenty_three_and_actions_to_one_ninety_one_fit(ctest_t *test) {
    static const uint16_t family[5] = {NAME_BYTES, NAME_BYTES, 0, 0, 0};
    static const uint16_t lengths[5] = {NAME_BYTES, NAME_BYTES, 0, NAME_BYTES, 0};
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_filled(DECLARE_FAMILY, ENDPOINTS_FAMILIES_MAX - 1, family), ENDPOINTS_ACCEPTED);
    for (uint16_t row = 0; row < ENDPOINTS_ACTIONS_MAX; row++) {
        record.row.address = endpoints_bench_front();
        record.row.row = row;
        rows_filled(&record, DECLARE_ACTION, lengths, 'a');
        record.wire[ROWS_HEADER_BYTES + 2 * NAME_BYTES - 1] = (unsigned char)('A' + row % 26);
        record.wire[ROWS_HEADER_BYTES + 2 * NAME_BYTES - 2] = (unsigned char)('A' + row / 26);
        record.wire[ROWS_HEADER_BYTES + 3 * NAME_BYTES - 1] = (unsigned char)('A' + row % 26);
        record.wire[ROWS_HEADER_BYTES + 3 * NAME_BYTES - 2] = (unsigned char)('A' + row / 26);
        rows_rehash(&record);
        CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_ACCEPTED);
    }
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.action_count, ENDPOINTS_ACTIONS_MAX);
}

static void t_family_and_action_rows_past_their_caps(ctest_t *test) {
    static const uint16_t family[5] = {NAME_BYTES, NAME_BYTES, 0, 0, 0};
    static const uint16_t lengths[5] = {NAME_BYTES, NAME_BYTES, 0, NAME_BYTES, 0};
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_filled(DECLARE_FAMILY, ENDPOINTS_FAMILIES_MAX, family), ENDPOINTS_FULL);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.family_count, 0);
    CHECK_EQ_U64(test, send_filled(DECLARE_ACTION, ENDPOINTS_ACTIONS_MAX, lengths), TWIN_SILENT);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.action_count, 0);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.ignored, 1);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.generation, 0);
}

static void t_texts_fill_to_their_cap_and_one_byte_more_is_full(ctest_t *test) {
    static const uint16_t big[5] = {NAME_BYTES, TEXT_TOOL_TITLE, ENDPOINTS_DESCRIPTION_MAX, 0, 0};
    uint32_t rest = ENDPOINTS_TEXT_MAX - TEXT_TOOLS * (NAME_BYTES + TEXT_TOOL_TITLE + ENDPOINTS_DESCRIPTION_MAX);
    uint16_t last[5] = {NAME_BYTES, (uint16_t)(rest - NAME_BYTES - ENDPOINTS_DESCRIPTION_MAX), ENDPOINTS_DESCRIPTION_MAX, 0, 0};
    static const uint16_t tiny[5] = {NAME_BYTES, 1, 0, 0, 0};
    CHECK(test, twin_open_front());
    for (uint32_t number = 0; number < TEXT_TOOLS; number++) {
        CHECK_EQ_U64(test, send_numbered_tool((uint16_t)number, big, number), ENDPOINTS_ACCEPTED);
    }
    CHECK_EQ_U64(test, send_numbered_tool(TEXT_TOOLS, last, TEXT_TOOLS), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, endpoints_bench_state()->texts.used, ENDPOINTS_TEXT_MAX);
    CHECK_EQ_U64(test, send_numbered_tool(TEXT_TOOLS + 1, tiny, 900), ENDPOINTS_FULL);
    CHECK_EQ_U64(test, send_numbered_tool(TEXT_TOOLS, last, TEXT_TOOLS), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_numbered_tool(3, big, 901), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_numbered_tool(4, tiny, 4), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_numbered_tool(TEXT_TOOLS + 1, tiny, 900), ENDPOINTS_ACCEPTED);
    CHECK(test, endpoints_bench_texts_sound(endpoints_bench_state()));
}

static void t_list_strings_fill_to_their_cap_and_one_byte_more_is_full(ctest_t *test) {
    static const uint16_t schema[5] = {NAME_BYTES, 0, 0, ENDPOINTS_SCHEMA_MAX, 0};
    static const uint16_t small[5] = {NAME_BYTES, 0, 0, 1, 0};
    static const uint16_t bare[5] = {NAME_BYTES, 0, 3, 0, 0};
    CHECK(test, twin_open_front());
    for (uint32_t number = 0; number < LIST_TOOLS; number++) {
        CHECK_EQ_U64(test, send_numbered_tool((uint16_t)number, schema, number), ENDPOINTS_ACCEPTED);
    }
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.list_bytes, ENDPOINTS_LIST_MAX);
    CHECK_EQ_U64(test, send_numbered_tool(LIST_TOOLS, small, 50), ENDPOINTS_FULL);
    CHECK_EQ_U64(test, send_numbered_tool(LIST_TOOLS, bare, 50), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_numbered_tool(2, schema, 51), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.list_bytes, ENDPOINTS_LIST_MAX);
}

CTEST_SUITE("endpoints_caps",
            {"tool_strings_at_their_caps_fit_one_past_is_malformed", t_tool_strings_at_their_caps_fit_and_one_past_is_malformed},
            {"family_and_action_strings_at_their_caps_fit", t_family_and_action_strings_at_their_caps_fit},
            {"server_strings_at_their_caps_fit_one_past_is_malformed",
             t_server_strings_at_their_caps_fit_and_one_past_is_malformed},
            {"endpoint_paths_and_rows_fit_to_their_caps", t_endpoint_paths_and_rows_fit_to_their_caps},
            {"one_hundred_sixty_tools_fit_and_the_next_is_full", t_one_hundred_sixty_tools_fit_and_the_next_is_full},
            {"families_to_23_and_actions_to_191_fit", t_families_to_twenty_three_and_actions_to_one_ninety_one_fit},
            {"a_family_past_23_is_full_an_action_past_191_unanswered",
             t_family_and_action_rows_past_their_caps},
            {"texts_fill_to_their_cap_and_one_byte_more_is_full", t_texts_fill_to_their_cap_and_one_byte_more_is_full},
            {"list_strings_fill_to_their_cap_one_byte_more_is_full",
             t_list_strings_fill_to_their_cap_and_one_byte_more_is_full})
