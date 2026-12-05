#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"

enum { FAMILIES = 15, TOOL_ROWS = 97, TOOL_TABLES = 15, NAME_BYTES = 64, NOTIFICATIONS_INDEX = 9 };

static golden_file family_file(size_t index) {
    const golden_file files[FAMILIES] = {golden_calendar(), golden_people(), golden_sync(), golden_feedback(), golden_money(),
                                         golden_pos(), golden_reservations(), golden_shifts(), golden_cash(),
                                         golden_notifications(), golden_bank(), golden_invoices(), golden_books(),
                                         golden_monthend(), golden_labour()};
    return files[index];
}

static bool family_declared(const char *name) {
    for (uint16_t index = 0; index < front_table.family_count; index++) {
        if (strcmp(front_table.families[index].name, name) == 0) return true;
    }
    return false;
}

static void t_all_fifteen_families_are_declared(ctest_t *test) {
    char name[NAME_BYTES];
    CHECK_EQ_U64(test, front_table.family_count, FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, 99);
    for (size_t index = 0; index < FAMILIES; index++) {
        CHECK(test, golden_value(family_file(index), (golden_key){"family.name", 0}, name, sizeof name));
        CHECK(test, family_declared(name));
    }
}

static bool family_is_golden(const char *name) {
    for (size_t index = 0; index < FAMILIES; index++) {
        if (golden_equals(family_file(index), "family.name", 0, name)) return true;
    }
    return false;
}

static void t_only_families_of_present_subsystems_are_declared(ctest_t *test) {
    for (uint16_t index = 0; index < front_table.family_count; index++) {
        CHECK(test, family_is_golden(front_table.families[index].name));
        CHECK_EQ_U64(test, front_table.families[index].order, index);
    }
}

static void t_every_action_belongs_to_a_declared_family(ctest_t *test) {
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        CHECK(test, family_declared(front_table.actions[index].family));
    }
}

static void t_the_mcp_endpoint_is_a_row(ctest_t *test) {
    unsigned char wire[64];
    const unsigned char expected[20] = {0x04, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, '/', 'm', 'c', 'p'};
    declare_ref ref = {.row_kind = DECLARE_ENDPOINT, .row = 0};
    CHECK_EQ_U64(test, front_table.endpoint_count, 1);
    CHECK_EQ_STR(test, front_table.endpoints[0].path, "/mcp");
    CHECK_EQ_U64(test, front_table.endpoints[0].verbs, 1u << (HTTPROUTE_POST - 1));
    CHECK_EQ_U64(test, front_table.endpoints[0].serve, 1);
    CHECK_EQ_U64(test, declare_wire_write(&front_table, ref, wire, sizeof wire), sizeof expected);
    CHECK_EQ_MEM(test, wire, sizeof expected, expected, sizeof expected);
}

static char tool_names[TOOL_ROWS][NAME_BYTES];
static declare_tool tool_rows[TOOL_ROWS];
static declare_table tool_tables[TOOL_TABLES - 1];

static uint16_t fill_tools(golden_file file, uint16_t used) {
    size_t count = golden_count(file, "tool.name");
    for (size_t index = 0; index < count; index++) {
        (void)golden_value(file, (golden_key){"tool.name", index}, tool_names[used + index], NAME_BYTES);
        tool_rows[used + index] = (declare_tool){.name = tool_names[used + index]};
    }
    return (uint16_t)(used + count);
}

static void t_every_action_runs_a_tool_of_the_golden_toolsets(ctest_t *test) {
    const declare_table *tables[TOOL_TABLES] = {&front_table};
    uint16_t total = 0;
    declare_clash clash;
    for (size_t index = 0; index < TOOL_TABLES - 1; index++) {
        golden_file file = family_file(index < NOTIFICATIONS_INDEX ? index : index + 1u);
        uint16_t used = fill_tools(file, total);
        tool_tables[index] = (declare_table){.tools = tool_rows + total, .tool_count = (uint16_t)(used - total)};
        tables[index + 1] = &tool_tables[index];
        total = used;
    }
    CHECK_EQ_U64(test, total + front_table.tool_count, front_table.action_count);
    CHECK_EQ_U64(test, declare_tables_check(tables, TOOL_TABLES, &clash), DECLARE_FINE);
}

static void t_declare_table_check_passes(ctest_t *test) {
    CHECK_EQ_U64(test, declare_table_check(&front_table), DECLARE_FINE);
}

CTEST_SUITE("front_table_shape", {"all_fifteen_families_are_declared", t_all_fifteen_families_are_declared},
            {"only_families_of_present_subsystems_are_declared", t_only_families_of_present_subsystems_are_declared},
            {"every_action_belongs_to_a_declared_family", t_every_action_belongs_to_a_declared_family},
            {"the_mcp_endpoint_is_a_row", t_the_mcp_endpoint_is_a_row},
            {"every_action_runs_a_tool_of_the_golden_toolsets", t_every_action_runs_a_tool_of_the_golden_toolsets},
            {"declare_table_check_passes", t_declare_table_check_passes})
