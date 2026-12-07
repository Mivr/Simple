#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "lib/view/declare/tests/kit.h"

static declare_tool tools[ENDPOINTS_TOOLS_MAX + 1];
static declare_family families[ENDPOINTS_FAMILIES_MAX + 1];
static declare_action actions[ENDPOINTS_ACTIONS_MAX + 1];
static declare_endpoint endpoints[ENDPOINTS_ROWS_MAX + 1];
static declare_server server;
static declare_table table;

static void reset(void) {
    memset(tools, 0, sizeof tools);
    memset(families, 0, sizeof families);
    memset(actions, 0, sizeof actions);
    memset(endpoints, 0, sizeof endpoints);
    server = (declare_server){.name = "srv"};
    table = (declare_table){.tools = tools, .families = families, .actions = actions, .server = &server,
                            .endpoints = endpoints, .tool_count = 2, .family_count = 2, .action_count = 2,
                            .endpoint_count = 2};
    tools[0].name = "first";
    tools[1].name = "second";
    families[0].name = "one";
    families[1].name = "two";
    actions[0] = (declare_action){.family = "one", .name = "do", .tool = "first"};
    actions[1] = (declare_action){.family = "two", .name = "do", .tool = "second"};
    endpoints[0] = (declare_endpoint){.path = "/mcp", .verbs = 1, .serve = 1};
    endpoints[1] = (declare_endpoint){.path = "/other", .verbs = 1, .serve = 1, .order = 1};
}

static void t_check_accepts_a_sound_table_and_an_empty_one(ctest_t *test) {
    static const declare_table empty = {0};
    reset();
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_FINE);
    CHECK_EQ_U64(test, declare_table_check(&empty), DECLARE_FINE);
}

static void t_check_accepts_every_count_at_its_cap(ctest_t *test) {
    reset();
    table.tool_count = ENDPOINTS_TOOLS_MAX;
    table.family_count = ENDPOINTS_FAMILIES_MAX;
    table.action_count = ENDPOINTS_ACTIONS_MAX;
    table.endpoint_count = ENDPOINTS_ROWS_MAX;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_FINE);
}

static void t_check_refuses_a_count_past_its_cap(ctest_t *test) {
    reset();
    table.tool_count = ENDPOINTS_TOOLS_MAX + 1;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    table.family_count = ENDPOINTS_FAMILIES_MAX + 1;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    table.action_count = ENDPOINTS_ACTIONS_MAX + 1;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    table.endpoint_count = ENDPOINTS_ROWS_MAX + 1;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
}

static void t_check_refuses_a_count_without_its_rows(ctest_t *test) {
    reset();
    table.tools = NULL;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    table.families = NULL;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    table.actions = NULL;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    table.endpoints = NULL;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    CHECK_EQ_U64(test, declare_table_check(NULL), DECLARE_E_COUNT);
}

static void t_check_refuses_a_name_held_twice(ctest_t *test) {
    reset();
    tools[1].name = "first";
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TWICE);
    reset();
    families[1].name = "one";
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TWICE);
    reset();
    actions[1].family = "one";
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TWICE);
    reset();
    actions[1].tool = "first";
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TWICE);
    reset();
    endpoints[1].path = "/mcp";
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TWICE);
}

static void t_check_lets_retired_rows_share_the_empty_name(ctest_t *test) {
    reset();
    tools[0].name = "";
    tools[1].name = NULL;
    families[0].name = "";
    families[1].name = "";
    actions[0] = (declare_action){0};
    actions[1] = (declare_action){0};
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_FINE);
}

static void t_check_names_the_first_problem_in_a_fixed_order(ctest_t *test) {
    reset();
    tools[1].name = "first";
    families[0].title = view_declare_kit_filled(0, 't', ENDPOINTS_TITLE_MAX + 1);
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TEXT);
    endpoints[0].reserved[0] = 1;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_TEXT);
    table.endpoint_count = ENDPOINTS_ROWS_MAX + 1;
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_COUNT);
    reset();
    tools[1].annotations = 9;
    actions[0].summary = view_declare_kit_filled(0, 's', ENDPOINTS_SUMMARY_MAX + 1);
    CHECK_EQ_U64(test, declare_table_check(&table), DECLARE_E_WIRE);
}

CTEST_SUITE("declare_check",
            {"check_accepts_a_sound_table_and_an_empty_one", t_check_accepts_a_sound_table_and_an_empty_one},
            {"check_accepts_every_count_at_its_cap", t_check_accepts_every_count_at_its_cap},
            {"check_refuses_a_count_past_its_cap", t_check_refuses_a_count_past_its_cap},
            {"check_refuses_a_count_without_its_rows", t_check_refuses_a_count_without_its_rows},
            {"check_refuses_a_name_held_twice", t_check_refuses_a_name_held_twice},
            {"check_lets_retired_rows_share_the_empty_name", t_check_lets_retired_rows_share_the_empty_name},
            {"check_names_the_first_problem_in_a_fixed_order", t_check_names_the_first_problem_in_a_fixed_order})
