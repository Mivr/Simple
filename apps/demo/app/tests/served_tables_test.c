#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/served_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/view/declare/declare.h"
#include "systems/demo_front/system/demo_front_table.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"
#include "systems/demo_tally/system/tally_system.h"

static void same_table(ctest_t *test, const declare_table *list, const declare_table *initial) {
    CHECK(test, list->tools == initial->tools);
    CHECK(test, list->families == initial->families);
    CHECK(test, list->actions == initial->actions);
    CHECK(test, list->server == initial->server);
    CHECK(test, list->endpoints == initial->endpoints);
    CHECK_EQ_U64(test, list->tool_count, initial->tool_count);
    CHECK_EQ_U64(test, list->family_count, initial->family_count);
    CHECK_EQ_U64(test, list->action_count, initial->action_count);
    CHECK_EQ_U64(test, list->endpoint_count, initial->endpoint_count);
}

static void t_every_tool_is_declared_once_and_runs_once(ctest_t *test) {
    declare_clash clash = {0};
    CHECK_EQ_U64(test, declare_tables_check(demo_served_tables, DEMO_SERVED_TABLES, &clash), DECLARE_FINE);
    CHECK_EQ_U64(test, counts_ask_table.tool_count + demo_front_table.tool_count, 2);
    CHECK_EQ_U64(test, demo_front_table.action_count, 2);
}

static void t_the_table_list_is_every_declare_rows_table(ctest_t *test) {
    served_rows rows[DEMO_SERVED_TABLES + 2];
    uint16_t count = served_rows_find(rows, DEMO_SERVED_TABLES + 2);
    CHECK_EQ_U64(test, count, DEMO_SERVED_TABLES);
    for (uint16_t index = 0; index < count && index < DEMO_SERVED_TABLES; index++) {
        CHECK(test, rows[index].state != NULL);
        if (rows[index].state != NULL) same_table(test, demo_served_tables[index], &rows[index].state->table);
    }
}

static void t_the_list_names_tally_and_then_front(ctest_t *test) {
    CHECK(test, demo_served_tables[0] == &counts_ask_table);
    CHECK(test, demo_served_tables[1] == &demo_front_table);
}

static void t_the_check_passes_the_served_tables(ctest_t *test) {
    char problem[64] = "untouched";
    CHECK(test, demo_served_check(NULL, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "untouched");
}

static void t_a_tool_in_two_tables_stops_the_check(ctest_t *test) {
    const declare_table *twice[3] = {&counts_ask_table, &counts_ask_table, &demo_front_table};
    demo_served_list list = {.tables = twice, .count = 3};
    char problem[64];
    CHECK(test, !demo_served_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool counter_add is declared twice");
}

static void t_a_tool_no_action_runs_stops_the_check(ctest_t *test) {
    const declare_table *alone[1] = {&counts_ask_table};
    demo_served_list list = {.tables = alone, .count = 1};
    char problem[64];
    CHECK(test, !demo_served_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool counter_add does not run from exactly one action");
}

static void t_an_action_naming_no_tool_stops_the_check(ctest_t *test) {
    const declare_table *front[1] = {&demo_front_table};
    demo_served_list list = {.tables = front, .count = 1};
    char problem[64];
    CHECK(test, !demo_served_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool counter_add does not run from exactly one action");
}

static void t_a_problem_longer_than_its_room_stays_inside_it(ctest_t *test) {
    const declare_table *twice[3] = {&counts_ask_table, &counts_ask_table, &demo_front_table};
    demo_served_list list = {.tables = twice, .count = 3};
    char problem[8] = "x";
    CHECK(test, !demo_served_check(&list, problem, sizeof problem));
    CHECK(test, strlen(problem) < sizeof problem);
    CHECK_EQ_U64(test, strncmp(problem, "tool ", strlen(problem)), 0);
}

static void t_no_tables_stop_the_check_as_a_count(ctest_t *test) {
    demo_served_list list = {.tables = demo_served_tables, .count = 0};
    char problem[64];
    CHECK(test, !demo_served_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the tool tables are too many or too large");
}

static void t_the_phase_1_application_is_unchanged(ctest_t *test) {
    CHECK_EQ_STR(test, demo_application.name, "demo");
    CHECK_EQ_U64(test, demo_application.system_count, 2);
    CHECK(test, demo_application.systems[DEMO_KIOSK] == &kiosk_system);
    CHECK(test, demo_application.systems[DEMO_TALLY] == &tally_system);
    CHECK_EQ_U64(test, demo_application.route_count, 4);
    CHECK_EQ_U64(test, DEMO_PLAN_KINDS, 26);
    CHECK_EQ_U64(test, DEMO_PLAN_REFS, 19);
    CHECK_EQ_U64(test, DEMO_PLAN_INSTANCES, 4);
    CHECK_EQ_U64(test, demo_application.routes[3].into_kind, DESK_ROLL_PRESENT);
}

CTEST_SUITE("served_tables",
            {"every_tool_is_declared_once_and_runs_once", t_every_tool_is_declared_once_and_runs_once},
            {"the_table_list_is_every_declare_rows_table", t_the_table_list_is_every_declare_rows_table},
            {"the_list_names_tally_and_then_front", t_the_list_names_tally_and_then_front},
            {"the_check_passes_the_served_tables", t_the_check_passes_the_served_tables},
            {"a_tool_in_two_tables_stops_the_check", t_a_tool_in_two_tables_stops_the_check},
            {"a_tool_no_action_runs_stops_the_check", t_a_tool_no_action_runs_stops_the_check},
            {"an_action_naming_no_tool_stops_the_check", t_an_action_naming_no_tool_stops_the_check},
            {"a_problem_longer_than_its_room_stays_inside_it",
             t_a_problem_longer_than_its_room_stays_inside_it},
            {"no_tables_stop_the_check_as_a_count", t_no_tables_stop_the_check_as_a_count},
            {"the_phase_1_application_is_unchanged", t_the_phase_1_application_is_unchanged})
