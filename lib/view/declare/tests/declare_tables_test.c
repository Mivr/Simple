#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

enum { NAME_BYTES = 24, FAMILY_TOTAL = 15, FRONT = 0 };

static declare_tool pool_tools[ENDPOINTS_TOOLS_MAX + 1];
static declare_action pool_actions[ENDPOINTS_TOOLS_MAX + 1];
static declare_family pool_families[FAMILY_TOTAL];
static char tool_names[ENDPOINTS_TOOLS_MAX + 1][NAME_BYTES];
static char action_names[ENDPOINTS_TOOLS_MAX + 1][NAME_BYTES];
static char family_names[FAMILY_TOTAL][NAME_BYTES];
static declare_table tables[DECLARE_TABLES_MAX + 1];
static const declare_table *list[DECLARE_TABLES_MAX + 1];
static uint16_t list_count;
static const declare_action extra_action = {.family = "fam_0", .name = "extra", .tool = "tool_2"};

static void name_rows(uint16_t tool_count) {
    for (uint16_t index = 0; index < tool_count; index++) {
        (void)snprintf(tool_names[index], NAME_BYTES, "tool_%u", (unsigned)index);
        (void)snprintf(action_names[index], NAME_BYTES, "act_%u", (unsigned)index);
        pool_tools[index] = (declare_tool){.name = tool_names[index]};
        pool_actions[index] = (declare_action){.family = family_names[index % FAMILY_TOTAL], .name = action_names[index],
                                               .tool = tool_names[index]};
    }
    for (uint16_t index = 0; index < FAMILY_TOTAL; index++) {
        (void)snprintf(family_names[index], NAME_BYTES, "fam_%u", (unsigned)index);
        pool_families[index] = (declare_family){.name = family_names[index], .order = index};
    }
}

static void build(uint16_t tool_count, uint16_t tool_tables) {
    uint16_t per_table = (uint16_t)((tool_count + tool_tables - 1) / tool_tables);
    memset(tables, 0, sizeof tables);
    name_rows(tool_count);
    tables[FRONT] = (declare_table){.families = pool_families, .actions = pool_actions, .family_count = FAMILY_TOTAL,
                                    .action_count = tool_count};
    for (uint16_t index = 0; index < tool_tables; index++) {
        uint16_t start = (uint16_t)(index * per_table);
        uint16_t left = start < tool_count ? (uint16_t)(tool_count - start) : 0;
        tables[index + 1] = (declare_table){.tools = pool_tools + (left > 0 ? start : 0),
                                            .tool_count = left < per_table ? left : per_table};
    }
    list_count = (uint16_t)(tool_tables + 1);
    for (uint16_t index = 0; index < list_count; index++) list[index] = &tables[index];
}

static void t_shared(ctest_t *test) {
    declare_clash clash = {0};
    build(4, 2);
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_FINE);
    pool_tools[3].name = tool_names[0];
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_SHARED);
    CHECK_EQ_U64(test, clash.first_table, 1);
    CHECK_EQ_U64(test, clash.first_row, 0);
    CHECK_EQ_U64(test, clash.second_table, 2);
    CHECK_EQ_U64(test, clash.second_row, 1);
}

static void t_shared_at_both_ends(ctest_t *test) {
    declare_clash clash = {0};
    build(DECLARE_TABLES_MAX - 1, DECLARE_TABLES_MAX - 1);
    CHECK_EQ_U64(test, list_count, DECLARE_TABLES_MAX);
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_FINE);
    pool_tools[DECLARE_TABLES_MAX - 2].name = tool_names[0];
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_SHARED);
    CHECK_EQ_U64(test, clash.first_table, 1);
    CHECK_EQ_U64(test, clash.second_table, DECLARE_TABLES_MAX - 1);
    CHECK_EQ_U64(test, clash.second_row, 0);
}

static void t_unknown_tool(ctest_t *test) {
    declare_clash clash = {0};
    build(4, 2);
    pool_actions[1].tool = "ghost";
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_UNRUN);
    CHECK_EQ_U64(test, clash.first_table, FRONT);
    CHECK_EQ_U64(test, clash.first_row, 1);
    CHECK_EQ_U64(test, clash.second_table, FRONT);
    CHECK_EQ_U64(test, clash.second_row, 1);
    pool_actions[1].tool = NULL;
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_UNRUN);
}

static void t_tool_without_action(ctest_t *test) {
    declare_clash clash = {0};
    build(4, 2);
    tables[FRONT].action_count = 3;
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_UNRUN);
    CHECK_EQ_U64(test, clash.first_table, 2);
    CHECK_EQ_U64(test, clash.first_row, 1);
    CHECK_EQ_U64(test, clash.second_table, 2);
    CHECK_EQ_U64(test, clash.second_row, 1);
}

static void t_tool_with_two_actions(ctest_t *test) {
    declare_clash clash = {0};
    build(4, 2);
    tables[1].actions = &extra_action;
    tables[1].action_count = 1;
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_UNRUN);
    CHECK_EQ_U64(test, clash.first_table, 2);
    CHECK_EQ_U64(test, clash.first_row, 0);
    CHECK_EQ_U64(test, clash.second_table, 1);
    CHECK_EQ_U64(test, clash.second_row, 0);
}

static void t_retired_skipped(ctest_t *test) {
    declare_clash clash = {7, 7, 7, 7};
    build(4, 2);
    pool_tools[1].name = "";
    pool_actions[1] = (declare_action){0};
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_FINE);
    CHECK_EQ_U64(test, clash.first_table + clash.first_row + clash.second_table + clash.second_row, 0);
    pool_tools[2].name = NULL;
    pool_actions[2].name = "";
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_FINE);
}

static void t_table_problem_first(ctest_t *test) {
    declare_clash clash = {0};
    build(4, 2);
    pool_tools[3].name = tool_names[0];
    pool_tools[3].annotations = 9;
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_WIRE);
    CHECK_EQ_U64(test, clash.first_table, 2);
    CHECK_EQ_U64(test, clash.second_table, 2);
    pool_tools[3].annotations = 0;
    pool_tools[2].name = tool_names[3];
    pool_tools[3].name = tool_names[3];
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_TWICE);
    CHECK_EQ_U64(test, clash.first_table, 2);
}

static void t_club_sized(ctest_t *test) {
    declare_clash clash = {0};
    build(99, 12);
    CHECK_EQ_U64(test, list_count, 13);
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_FINE);
    CHECK_EQ_U64(test, tables[FRONT].family_count, FAMILY_TOTAL);
    CHECK_EQ_U64(test, tables[FRONT].action_count, 99);
}

static void t_counts_arguments(ctest_t *test) {
    declare_clash clash = {1, 1, 1, 1};
    build(4, 2);
    CHECK_EQ_U64(test, declare_tables_check(NULL, list_count, &clash), DECLARE_E_COUNT);
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, NULL), DECLARE_E_COUNT);
    CHECK_EQ_U64(test, declare_tables_check(list, 0, &clash), DECLARE_E_COUNT);
    CHECK_EQ_U64(test, clash.first_table + clash.second_row, 0);
    CHECK_EQ_U64(test, declare_tables_check(list, DECLARE_TABLES_MAX + 1, &clash), DECLARE_E_COUNT);
    list[1] = NULL;
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_COUNT);
}

static void t_counts_limits(ctest_t *test) {
    declare_clash clash = {0};
    build(ENDPOINTS_TOOLS_MAX, DECLARE_TABLES_MAX - 1);
    CHECK_EQ_U64(test, list_count, DECLARE_TABLES_MAX);
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_FINE);
    build(ENDPOINTS_TOOLS_MAX + 1, DECLARE_TABLES_MAX - 1);
    CHECK_EQ_U64(test, declare_tables_check(list, list_count, &clash), DECLARE_E_COUNT);
    CHECK_EQ_U64(test, clash.first_table + clash.first_row + clash.second_table + clash.second_row, 0);
}

CTEST_SUITE("declare_tables",
            {"a_tool_in_two_tables_is_shared", t_shared},
            {"a_tool_in_the_first_and_the_last_of_80_tables_is_shared", t_shared_at_both_ends},
            {"an_action_naming_no_tool_is_unrun", t_unknown_tool},
            {"a_tool_no_action_runs_is_unrun", t_tool_without_action},
            {"a_tool_two_actions_run_is_unrun", t_tool_with_two_actions},
            {"a_retired_tool_is_skipped", t_retired_skipped},
            {"the_problem_of_one_table_comes_first", t_table_problem_first},
            {"a_club_sized_set_passes", t_club_sized},
            {"a_bad_argument_is_a_count_problem", t_counts_arguments},
            {"counts_at_and_past_their_limits", t_counts_limits})
