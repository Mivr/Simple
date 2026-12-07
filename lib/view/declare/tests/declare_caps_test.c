#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "lib/view/declare/tests/kit.h"

enum { KINDS = 5, TEXTS = 5, HEADER = 16 };

static const uint16_t caps[KINDS][TEXTS] = {
    {ENDPOINTS_NAME_MAX, ENDPOINTS_TITLE_MAX, ENDPOINTS_DESCRIPTION_MAX, ENDPOINTS_SCHEMA_MAX, 0},
    {ENDPOINTS_NAME_MAX, ENDPOINTS_TITLE_MAX, ENDPOINTS_SUMMARY_MAX, 0, 0},
    {ENDPOINTS_NAME_MAX, ENDPOINTS_NAME_MAX, ENDPOINTS_SUMMARY_MAX, ENDPOINTS_NAME_MAX, 0},
    {ENDPOINTS_NAME_MAX, ENDPOINTS_VERSION_MAX, ENDPOINTS_INSTRUCTIONS_MAX, ENDPOINTS_EMAIL_MAX, ENDPOINTS_SERVICE_MAX},
    {ENDPOINTS_PATH_MAX, 0, 0, 0, 0},
};
static const uint8_t text_counts[KINDS] = {4, 3, 4, 5, 1};

static declare_tool tool;
static declare_family family;
static declare_action action;
static declare_server server;
static declare_endpoint endpoint;
static const declare_table table = {.tools = &tool, .families = &family, .actions = &action, .server = &server,
                                    .endpoints = &endpoint, .tool_count = 1, .family_count = 1, .action_count = 1,
                                    .endpoint_count = 1};

static void reset_rows(void) {
    tool = (declare_tool){.name = "x", .title = "x", .description = "x", .schema = "x"};
    family = (declare_family){.name = "x", .title = "x", .summary = "x"};
    action = (declare_action){.family = "x", .name = "x", .summary = "x", .tool = "x"};
    server = (declare_server){.name = "x", .version = "x", .instructions = "x", .service_email = "x",
                              .service_name = "x"};
    endpoint = (declare_endpoint){.path = "x", .verbs = 1, .serve = 1};
}

static const char **text_slot(uint8_t row_kind, uint8_t index) {
    const char **tool_texts[] = {&tool.name, &tool.title, &tool.description, &tool.schema};
    const char **family_texts[] = {&family.name, &family.title, &family.summary};
    const char **action_texts[] = {&action.family, &action.name, &action.summary, &action.tool};
    const char **server_texts[] = {&server.name, &server.version, &server.instructions, &server.service_email,
                                   &server.service_name};
    switch (row_kind) {
    case DECLARE_TOOL: return tool_texts[index];
    case DECLARE_FAMILY: return family_texts[index];
    case DECLARE_ACTION: return action_texts[index];
    case DECLARE_SERVER: return server_texts[index];
    default: return &endpoint.path;
    }
}

static void set_text(uint8_t row_kind, uint8_t index, const char *text) {
    reset_rows();
    *text_slot(row_kind, index) = text;
}

static void check_at_cap(ctest_t *test, uint8_t row_kind, uint8_t index) {
    uint16_t cap = caps[row_kind - 1][index];
    uint32_t expected = HEADER + cap + text_counts[row_kind - 1] - 1;
    set_text(row_kind, index, view_declare_kit_filled(0, 'a', cap));
    CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(row_kind, 0)), expected);
    CHECK(test, kit_round_trip(&table, kit_ref(row_kind, 0)));
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_FINE);
}

static void check_past_cap(ctest_t *test, uint8_t row_kind, uint8_t index) {
    bool intact = false;
    set_text(row_kind, index, view_declare_kit_filled(0, 'a', caps[row_kind - 1][index] + 1u));
    CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(row_kind, 0)), 0);
    CHECK_EQ_U64(test, kit_write_guarded(&table, kit_ref(row_kind, 0), DECLARE_WIRE_MAX, &intact), 0);
    CHECK(test, intact);
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TEXT);
}

static void t_every_string_is_written_at_its_cap(ctest_t *test) {
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        for (uint8_t index = 0; index < text_counts[row_kind - 1]; index++) check_at_cap(test, row_kind, index);
    }
}

static void t_every_string_one_byte_past_its_cap_is_refused(ctest_t *test) {
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        for (uint8_t index = 0; index < text_counts[row_kind - 1]; index++) check_past_cap(test, row_kind, index);
    }
}

static void t_tool_at_every_cap_is_24784_bytes(ctest_t *test) {
    reset_rows();
    tool = (declare_tool){.name = view_declare_kit_filled(0, 'n', ENDPOINTS_NAME_MAX), .title = view_declare_kit_filled(1, 't', ENDPOINTS_TITLE_MAX),
                          .description = view_declare_kit_filled(2, 'd', ENDPOINTS_DESCRIPTION_MAX),
                          .schema = view_declare_kit_filled(3, 's', ENDPOINTS_SCHEMA_MAX), .annotations = DECLARE_READ_ONLY};
    CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(DECLARE_TOOL, 0)), 24784);
    CHECK(test, kit_round_trip(&table, kit_ref(DECLARE_TOOL, 0)));
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_FINE);
}

static void t_server_at_every_cap_is_8686_bytes(ctest_t *test) {
    reset_rows();
    server = (declare_server){.name = view_declare_kit_filled(0, 'n', ENDPOINTS_NAME_MAX),
                              .version = view_declare_kit_filled(1, 'v', ENDPOINTS_VERSION_MAX),
                              .instructions = view_declare_kit_filled(2, 'i', ENDPOINTS_INSTRUCTIONS_MAX),
                              .service_email = view_declare_kit_filled(3, 'e', ENDPOINTS_EMAIL_MAX),
                              .service_name = view_declare_kit_filled(4, 's', ENDPOINTS_SERVICE_MAX), .has_directory = 1};
    CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(DECLARE_SERVER, 0)), 8686);
    CHECK(test, kit_round_trip(&table, kit_ref(DECLARE_SERVER, 0)));
}

static void t_invalid_utf8_in_any_string_is_refused(ctest_t *test) {
    static const char *const invalid[] = {"\xff", "a\xc0\x80", "\xe2\x82", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\x80"};
    for (size_t sample = 0; sample < sizeof invalid / sizeof invalid[0]; sample++) {
        for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
            set_text(row_kind, (uint8_t)(text_counts[row_kind - 1] - 1), invalid[sample]);
            CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(row_kind, 0)), 0);
            CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TEXT);
        }
    }
}

static void t_multibyte_utf8_counts_its_bytes(ctest_t *test) {
    set_text(DECLARE_FAMILY, 2, "Caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x8e\xb5");
    CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(DECLARE_FAMILY, 0)), HEADER + 1 + 1 + 14);
    CHECK(test, kit_round_trip(&table, kit_ref(DECLARE_FAMILY, 0)));
}

static void check_wire_problem(ctest_t *test, uint8_t row_kind) {
    CHECK_EQ_U64(test, declare_wire_bytes(&table, kit_ref(row_kind, 0)), 0);
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_WIRE);
}

static void t_reserved_fields_and_unknown_bits_are_refused(ctest_t *test) {
    reset_rows();
    tool.reserved[6] = 1;
    check_wire_problem(test, DECLARE_TOOL);
    reset_rows();
    tool.annotations = 8;
    check_wire_problem(test, DECLARE_TOOL);
    reset_rows();
    family.reserved[2] = 1;
    check_wire_problem(test, DECLARE_FAMILY);
    reset_rows();
    server.reserved[0] = 1;
    check_wire_problem(test, DECLARE_SERVER);
    reset_rows();
    server.has_directory = 2;
    check_wire_problem(test, DECLARE_SERVER);
    reset_rows();
    endpoint.reserved[3] = 1;
    check_wire_problem(test, DECLARE_ENDPOINT);
}

static void t_annotations_are_the_five_values_mcp_serves(ctest_t *test) {
    for (uint8_t annotations = 0; annotations < 16; annotations++) {
        bool served = annotations == 0 || annotations == DECLARE_READ_ONLY || annotations == DECLARE_DESTRUCTIVE ||
                      annotations == DECLARE_IDEMPOTENT || annotations == (DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
        reset_rows();
        tool.annotations = annotations;
        CHECK_EQ_U64(test, kit_round_trip(&table, kit_ref(DECLARE_TOOL, 0)), served);
        CHECK_EQ_U64(test, declare_table_check(&table), served ? DECLARE_FINE : DECLARE_E_WIRE);
    }
}

CTEST_SUITE("declare_caps", {"every_string_is_written_at_its_cap", t_every_string_is_written_at_its_cap},
            {"every_string_one_byte_past_its_cap_is_refused", t_every_string_one_byte_past_its_cap_is_refused},
            {"tool_at_every_cap_is_24784_bytes", t_tool_at_every_cap_is_24784_bytes},
            {"server_at_every_cap_is_8686_bytes", t_server_at_every_cap_is_8686_bytes},
            {"invalid_utf8_in_any_string_is_refused", t_invalid_utf8_in_any_string_is_refused},
            {"multibyte_utf8_counts_its_bytes", t_multibyte_utf8_counts_its_bytes},
            {"reserved_fields_and_unknown_bits_are_refused", t_reserved_fields_and_unknown_bits_are_refused},
            {"annotations_are_the_five_values_mcp_serves", t_annotations_are_the_five_values_mcp_serves})
