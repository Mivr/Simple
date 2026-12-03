#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"
#include "tools/parity/golden/rows_bank.h"
#include "tools/parity/golden/rows_books.h"
#include "tools/parity/golden/rows_calendar.h"
#include "tools/parity/golden/rows_cash.h"
#include "tools/parity/golden/rows_feedback.h"
#include "tools/parity/golden/rows_invoices.h"
#include "tools/parity/golden/rows_labour.h"
#include "tools/parity/golden/rows_money.h"
#include "tools/parity/golden/rows_monthend.h"
#include "tools/parity/golden/rows_notifications.h"
#include "tools/parity/golden/rows_pos.h"
#include "tools/parity/golden/rows_shifts.h"
#include "tools/parity/golden/rows_sync.h"

enum { OTHER_FAMILIES = 13, TOOL_ROWS = 16, NAME_BYTES = 64 };

typedef struct {
    const unsigned char *bytes;
    const size_t *length;
} other_row;

static const other_row others[OTHER_FAMILIES] = {
    {golden_rows_bank, &golden_rows_bank_len}, {golden_rows_books, &golden_rows_books_len},
    {golden_rows_calendar, &golden_rows_calendar_len}, {golden_rows_cash, &golden_rows_cash_len},
    {golden_rows_feedback, &golden_rows_feedback_len}, {golden_rows_invoices, &golden_rows_invoices_len},
    {golden_rows_labour, &golden_rows_labour_len}, {golden_rows_money, &golden_rows_money_len},
    {golden_rows_monthend, &golden_rows_monthend_len}, {golden_rows_notifications, &golden_rows_notifications_len},
    {golden_rows_pos, &golden_rows_pos_len}, {golden_rows_shifts, &golden_rows_shifts_len},
    {golden_rows_sync, &golden_rows_sync_len}};

static golden_file other_file(size_t index) {
    return (golden_file){others[index].bytes, *others[index].length};
}

static bool family_declared(const char *name) {
    for (uint16_t index = 0; index < front_table.family_count; index++) {
        if (strcmp(front_table.families[index].name, name) == 0) return true;
    }
    return false;
}

static void t_only_families_of_present_subsystems_are_declared(ctest_t *test) {
    char name[NAME_BYTES];
    CHECK_EQ_U64(test, front_table.family_count, 2);
    CHECK(test, family_declared("people"));
    CHECK(test, family_declared("reservations"));
    for (size_t index = 0; index < OTHER_FAMILIES; index++) {
        CHECK(test, golden_value(other_file(index), (golden_key){"family.name", 0}, name, sizeof name));
        CHECK(test, !family_declared(name));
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

static uint16_t fill_tools(golden_file file, uint16_t used) {
    size_t count = golden_count(file, "tool.name");
    for (size_t index = 0; index < count; index++) {
        (void)golden_value(file, (golden_key){"tool.name", index}, tool_names[used + index], NAME_BYTES);
        tool_rows[used + index] = (declare_tool){.name = tool_names[used + index]};
    }
    return (uint16_t)(used + count);
}

static void t_every_action_runs_a_tool_of_the_golden_toolsets(ctest_t *test) {
    uint16_t people_count = fill_tools(golden_people(), 0);
    uint16_t total = fill_tools(golden_reservations(), people_count);
    declare_table people_table = {.tools = tool_rows, .tool_count = people_count};
    declare_table reservations_table = {.tools = tool_rows + people_count, .tool_count = (uint16_t)(total - people_count)};
    const declare_table *const tables[3] = {&front_table, &people_table, &reservations_table};
    declare_clash clash;
    CHECK_EQ_U64(test, total, front_table.action_count);
    CHECK_EQ_U64(test, declare_tables_check(tables, 3, &clash), DECLARE_FINE);
}

static void t_declare_table_check_passes(ctest_t *test) {
    CHECK_EQ_U64(test, declare_table_check(&front_table), DECLARE_FINE);
}

CTEST_SUITE("front_table_shape", {"only_families_of_present_subsystems_are_declared", t_only_families_of_present_subsystems_are_declared},
            {"every_action_belongs_to_a_declared_family", t_every_action_belongs_to_a_declared_family},
            {"the_mcp_endpoint_is_a_row", t_the_mcp_endpoint_is_a_row},
            {"every_action_runs_a_tool_of_the_golden_toolsets", t_every_action_runs_a_tool_of_the_golden_toolsets},
            {"declare_table_check_passes", t_declare_table_check_passes})
