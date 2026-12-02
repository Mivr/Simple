#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "lib/view/declare/tests/kit.h"

static const declare_tool pinned_tools[] = {
    {.name = "go", .title = "Go", .description = "Runs.", .schema = "{}",
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
    {.name = "bare", .title = NULL, .description = "", .schema = "{}", .annotations = DECLARE_READ_ONLY},
};
static const declare_family pinned_family = {.name = "fam", .title = "Fam", .summary = "Sum.", .order = 0x0102};
static const declare_action pinned_action = {.family = "fam", .name = "act", .summary = "Does.", .tool = "go"};
static const declare_server pinned_server = {.name = "srv", .version = "1.0", .instructions = "Hi.",
                                             .service_email = "r@example.org", .service_name = "Reader",
                                             .has_directory = 1};
static const declare_endpoint pinned_endpoint = {.path = "/mcp", .verbs = 1, .serve = 1, .order = 0x0203};
static const declare_table pinned = {.tools = pinned_tools, .families = &pinned_family, .actions = &pinned_action,
                                     .server = &pinned_server, .endpoints = &pinned_endpoint, .tool_count = 2,
                                     .family_count = 1, .action_count = 1, .endpoint_count = 1};

static const unsigned char tool_wire[] = {2, 0, 2, 0, 5, 0, 2, 0, 0, 0, 0, 0, 6, 0, 0, 0,
                                          'g', 'o', 'G', 'o', 'R', 'u', 'n', 's', '.', '{', '}'};
static const unsigned char bare_tool_wire[] = {4, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 1, 0, 0, 0,
                                               'b', 'a', 'r', 'e', '{', '}'};
static const unsigned char family_wire[] = {3, 0, 3, 0, 4, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 0,
                                            'f', 'a', 'm', 'F', 'a', 'm', 'S', 'u', 'm', '.'};
static const unsigned char action_wire[] = {3, 0, 3, 0, 5, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                            'f', 'a', 'm', 'a', 'c', 't', 'D', 'o', 'e', 's', '.', 'g', 'o'};
static const unsigned char server_wire[] = {3, 0, 3, 0, 3, 0, 13, 0, 6, 0, 0, 0, 0, 1, 0, 0,
                                            's', 'r', 'v', '1', '.', '0', 'H', 'i', '.',
                                            'r', '@', 'e', 'x', 'a', 'm', 'p', 'l', 'e', '.', 'o', 'r', 'g',
                                            'R', 'e', 'a', 'd', 'e', 'r'};
static const unsigned char endpoint_wire[] = {4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 2, 0, 0, 1, 1, '/', 'm', 'c', 'p'};

static void check_pinned(ctest_t *test, declare_ref ref, const unsigned char *expected, uint32_t expected_bytes) {
    bool intact = false;
    uint32_t bytes = kit_write_guarded(&pinned, ref, DECLARE_WIRE_MAX, &intact);
    CHECK_EQ_U64(test, bytes, expected_bytes);
    CHECK_EQ_U64(test, declare_wire_bytes(&pinned, ref), expected_bytes);
    CHECK(test, intact);
    CHECK_EQ_MEM(test, kit_wire(), bytes, expected, expected_bytes);
}

static void t_tool_wire_is_header_then_four_strings(ctest_t *test) {
    check_pinned(test, kit_ref(DECLARE_TOOL, 0), tool_wire, sizeof tool_wire);
}

static void t_absent_and_empty_strings_are_length_zero(ctest_t *test) {
    check_pinned(test, kit_ref(DECLARE_TOOL, 1), bare_tool_wire, sizeof bare_tool_wire);
}

static void t_family_wire_carries_order_little_endian(ctest_t *test) {
    check_pinned(test, kit_ref(DECLARE_FAMILY, 0), family_wire, sizeof family_wire);
}

static void t_action_wire_is_family_name_summary_tool(ctest_t *test) {
    check_pinned(test, kit_ref(DECLARE_ACTION, 0), action_wire, sizeof action_wire);
}

static void t_server_wire_has_five_strings_and_directory(ctest_t *test) {
    check_pinned(test, kit_ref(DECLARE_SERVER, 0), server_wire, sizeof server_wire);
}

static void t_endpoint_wire_has_path_order_verbs_serve(ctest_t *test) {
    check_pinned(test, kit_ref(DECLARE_ENDPOINT, 0), endpoint_wire, sizeof endpoint_wire);
}

static void t_write_needs_exactly_the_measured_capacity(ctest_t *test) {
    bool intact = false;
    declare_ref ref = kit_ref(DECLARE_SERVER, 0);
    CHECK_EQ_U64(test, kit_write_guarded(&pinned, ref, sizeof server_wire, &intact), sizeof server_wire);
    CHECK(test, intact);
    CHECK_EQ_U64(test, kit_write_guarded(&pinned, ref, sizeof server_wire - 1, &intact), 0);
    CHECK(test, intact);
    CHECK_EQ_U64(test, kit_write_guarded(&pinned, ref, 0, &intact), 0);
    CHECK(test, intact);
}

static void t_write_refuses_a_row_that_is_not_there(ctest_t *test) {
    static const declare_ref missing[] = {{.row_kind = DECLARE_TOOL, .row = 2},   {.row_kind = DECLARE_FAMILY, .row = 1},
                                          {.row_kind = DECLARE_ACTION, .row = 1}, {.row_kind = DECLARE_SERVER, .row = 1},
                                          {.row_kind = DECLARE_ENDPOINT, .row = 1}, {.row_kind = 0, .row = 0},
                                          {.row_kind = 6, .row = 0},             {.row_kind = 255, .row = 0},
                                          {.row_kind = DECLARE_TOOL, .reserved = 1, .row = 0}};
    bool intact = false;
    for (size_t index = 0; index < sizeof missing / sizeof missing[0]; index++) {
        CHECK_EQ_U64(test, declare_wire_bytes(&pinned, missing[index]), 0);
        CHECK_EQ_U64(test, kit_write_guarded(&pinned, missing[index], DECLARE_WIRE_MAX, &intact), 0);
        CHECK(test, intact);
    }
}

static void t_write_refuses_null_table_and_null_wire(ctest_t *test) {
    unsigned char wire[64] = {0};
    static const declare_table empty = {0};
    CHECK_EQ_U64(test, declare_wire_bytes(NULL, kit_ref(DECLARE_TOOL, 0)), 0);
    CHECK_EQ_U64(test, declare_wire_write(NULL, kit_ref(DECLARE_TOOL, 0), wire, sizeof wire), 0);
    CHECK_EQ_U64(test, declare_wire_write(&pinned, kit_ref(DECLARE_TOOL, 0), NULL, DECLARE_WIRE_MAX), 0);
    CHECK_EQ_U64(test, declare_wire_bytes(&empty, kit_ref(DECLARE_SERVER, 0)), 0);
    CHECK_EQ_U64(test, declare_wire_bytes(&empty, kit_ref(DECLARE_TOOL, 0)), 0);
}

static void t_two_writes_of_one_row_are_equal(ctest_t *test) {
    unsigned char first[64];
    unsigned char second[64];
    unsigned char first_hash[DECLARE_HASH_BYTES];
    unsigned char second_hash[DECLARE_HASH_BYTES];
    uint32_t first_bytes = declare_wire_write(&pinned, kit_ref(DECLARE_ACTION, 0), first, sizeof first);
    uint32_t second_bytes;
    memset(second, 0x5A, sizeof second);
    second_bytes = declare_wire_write(&pinned, kit_ref(DECLARE_ACTION, 0), second, sizeof second);
    CHECK_EQ_MEM(test, first, first_bytes, second, second_bytes);
    declare_wire_hash(first, first_bytes, first_hash);
    declare_wire_hash(second, second_bytes, second_hash);
    CHECK_EQ_MEM(test, first_hash, sizeof first_hash, second_hash, sizeof second_hash);
}

CTEST_SUITE("declare_wire", {"tool_wire_is_header_then_four_strings", t_tool_wire_is_header_then_four_strings},
            {"absent_and_empty_strings_are_length_zero", t_absent_and_empty_strings_are_length_zero},
            {"family_wire_carries_order_little_endian", t_family_wire_carries_order_little_endian},
            {"action_wire_is_family_name_summary_tool", t_action_wire_is_family_name_summary_tool},
            {"server_wire_has_five_strings_and_directory", t_server_wire_has_five_strings_and_directory},
            {"endpoint_wire_has_path_order_verbs_serve", t_endpoint_wire_has_path_order_verbs_serve},
            {"write_needs_exactly_the_measured_capacity", t_write_needs_exactly_the_measured_capacity},
            {"write_refuses_a_row_that_is_not_there", t_write_refuses_a_row_that_is_not_there},
            {"write_refuses_null_table_and_null_wire", t_write_refuses_null_table_and_null_wire},
            {"two_writes_of_one_row_are_equal", t_two_writes_of_one_row_are_equal})
