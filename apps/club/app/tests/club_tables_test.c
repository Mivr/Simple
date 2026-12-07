#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/view/declare/declare.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_tools.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/system/venue_system.h"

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

static void t_every_tool_is_declared_once_and_run_by_one_action(ctest_t *test) {
    declare_clash clash = {0};
    CHECK_EQ_U64(test, declare_tables_check(club_tables, CLUB_TABLES, &clash), DECLARE_FINE);
    CHECK_EQ_U64(test, calendar_table.tool_count + people_table.tool_count + reservations_tool_table.tool_count +
                           staff_tool_table.tool_count + feedback_table.tool_count, 38);
    CHECK_EQ_U64(test, money_table.tool_count + pos_table.tool_count + bank_table.tool_count + invoices_table.tool_count +
                           books_table.tool_count, 57);
    CHECK_EQ_U64(test, sync_table.tool_count, 2);
    CHECK_EQ_U64(test, front_table.tool_count, 2);
    CHECK_EQ_U64(test, front_table.family_count, 15);
    CHECK_EQ_U64(test, front_table.action_count, 99);
}

static void t_the_table_list_is_every_declare_rows_table(ctest_t *test) {
    club_rows rows[CLUB_TABLES + 2];
    uint16_t count = club_rows_find(rows, CLUB_TABLES + 2);
    CHECK_EQ_U64(test, count, CLUB_TABLES);
    for (uint16_t index = 0; index < count && index < CLUB_TABLES; index++) {
        CHECK(test, rows[index].state != NULL);
        if (rows[index].state != NULL) same_table(test, club_tables[index], &rows[index].state->table);
    }
}

static const declare_table *const listed_tables[CLUB_TABLES] = {
    &calendar_table, &people_table, &reservations_tool_table, &staff_tool_table, &feedback_table, &money_table,
    &pos_table,      &bank_table,   &invoices_table,          &books_table,      &sync_table,     &front_table};

static void t_the_list_names_each_systems_tables_in_system_order(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_TABLES; index++) CHECK(test, club_tables[index] == listed_tables[index]);
}

static const uint16_t rows_system[CLUB_TABLES] = {CLUB_VENUE, CLUB_VENUE, CLUB_VENUE, CLUB_VENUE, CLUB_VENUE, CLUB_MONEY,
                                                  CLUB_MONEY, CLUB_MONEY, CLUB_MONEY, CLUB_MONEY, CLUB_OUTSIDE, CLUB_FRONT};
static const uint16_t rows_slot[CLUB_TABLES] = {1, 2, 3, 4, 5, 1, 2, 3, 4, 5, OUTSIDE_SYNC_SLOT, 1};

static void t_the_declare_rows_name_their_systems_by_number(ctest_t *test) {
    club_rows rows[CLUB_TABLES + 2];
    uint16_t count = club_rows_find(rows, CLUB_TABLES + 2);
    CHECK_EQ_U64(test, count, CLUB_TABLES);
    for (uint16_t index = 0; index < count && index < CLUB_TABLES; index++) {
        CHECK_EQ_U64(test, rows[index].system, rows_system[index]);
        CHECK_EQ_U64(test, rows[index].state->progress.own.system, rows_system[index] + 1u);
        CHECK_EQ_U64(test, rows[index].state->progress.own.slot, rows_slot[index]);
    }
    CHECK_EQ_U64(test, MONEY_SYSTEM_NUMBER, CLUB_MONEY + 1u);
    CHECK_EQ_U64(test, OUTSIDE_SYSTEM_NUMBER, CLUB_OUTSIDE + 1u);
    CHECK_EQ_U64(test, VENUE_SYSTEM_NUMBER, CLUB_VENUE + 1u);
}

static const ev_instance *instance_of(const ev_system *system, const ev_module *module) {
    for (uint16_t part = 0; part < system->subsystem_count; part++) {
        for (uint16_t slot = 0; slot < system->subsystems[part].instance_count; slot++) {
            if (system->subsystems[part].instances[slot].module == module) return &system->subsystems[part].instances[slot];
        }
    }
    return NULL;
}

static void t_fronts_three_addresses_name_system_4(ctest_t *test) {
    const ev_system *front = club_application.systems[CLUB_FRONT];
    const ev_instance *endpoints = instance_of(front, &endpoints_module);
    const ev_instance *outcall = instance_of(front, &outcall_module);
    club_rows rows[CLUB_TABLES + 2];
    CHECK_EQ_U64(test, club_rows_find(rows, CLUB_TABLES + 2), CLUB_TABLES);
    CHECK_EQ_U64(test, CLUB_FRONT + 1u, 4);
    CHECK(test, endpoints != NULL && outcall != NULL);
    if (endpoints == NULL || outcall == NULL) return;
    CHECK_EQ_U64(test, ((const endpoints_state *)endpoints->initial)->own.system, 4);
    CHECK_EQ_U64(test, rows[CLUB_TABLES - 1].state->progress.own.system, 4);
    CHECK_EQ_U64(test, ((const outcall_state *)outcall->initial)->blobs.system, 4);
}

static void t_the_check_passes_the_club_tables(ctest_t *test) {
    char problem[64] = "untouched";
    CHECK(test, club_check(NULL, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "untouched");
}

static void t_a_tool_in_two_tables_stops_the_check(ctest_t *test) {
    const declare_table *twice[4] = {&people_table, &people_table, &reservations_tool_table, &front_table};
    club_list list = {.tables = twice, .count = 4};
    char problem[64];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "tool list_people is declared twice");
}

static void t_a_tool_no_action_runs_stops_the_check(ctest_t *test) {
    const declare_table *without_front[2] = {&people_table, &reservations_tool_table};
    club_list list = {.tables = without_front, .count = 2};
    char problem[96];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_an_action_naming_no_tool_stops_the_check(ctest_t *test) {
    const declare_table *without_people[2] = {&reservations_tool_table, &front_table};
    club_list list = {.tables = without_people, .count = 2};
    char problem[96];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_a_problem_longer_than_its_room_stays_inside_it(ctest_t *test) {
    const declare_table *twice[4] = {&people_table, &people_table, &reservations_tool_table, &front_table};
    club_list list = {.tables = twice, .count = 4};
    char problem[8] = "x";
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strlen(problem) < sizeof problem);
    CHECK_EQ_U64(test, strncmp(problem, "tool ", strlen(problem)), 0);
}

static void t_a_list_without_a_money_table_stops_the_check(ctest_t *test) {
    const declare_table *without_money[CLUB_TABLES - 1];
    club_list list = {.tables = without_money, .count = CLUB_TABLES - 1};
    char problem[96];
    for (uint16_t index = 0; index < CLUB_TABLES - 1; index++) without_money[index] = club_tables[index < 5 ? index : index + 1];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_a_list_without_the_sync_table_stops_the_check(ctest_t *test) {
    const declare_table *without_sync[CLUB_TABLES - 1];
    club_list list = {.tables = without_sync, .count = CLUB_TABLES - 1};
    char problem[96];
    for (uint16_t index = 0; index < CLUB_TABLES - 1; index++) without_sync[index] = club_tables[index < 10 ? index : index + 1];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK(test, strstr(problem, "does not run from exactly one action") != NULL);
}

static void t_no_tables_stop_the_check_as_a_count(ctest_t *test) {
    club_list list = {.tables = club_tables, .count = 0};
    char problem[64];
    CHECK(test, !club_check(&list, problem, sizeof problem));
    CHECK_EQ_STR(test, problem, "the tool tables are too many or too large");
}

CTEST_SUITE("club_tables",
            {"every_tool_is_declared_once_and_run_by_one_action", t_every_tool_is_declared_once_and_run_by_one_action},
            {"the_table_list_is_every_declare_rows_table", t_the_table_list_is_every_declare_rows_table},
            {"the_list_names_each_systems_tables_in_system_order", t_the_list_names_each_systems_tables_in_system_order},
            {"the_declare_rows_name_their_systems_by_number", t_the_declare_rows_name_their_systems_by_number},
            {"fronts_three_addresses_name_system_4", t_fronts_three_addresses_name_system_4},
            {"the_check_passes_the_club_tables", t_the_check_passes_the_club_tables},
            {"a_tool_in_two_tables_stops_the_check", t_a_tool_in_two_tables_stops_the_check},
            {"a_tool_no_action_runs_stops_the_check", t_a_tool_no_action_runs_stops_the_check},
            {"an_action_naming_no_tool_stops_the_check", t_an_action_naming_no_tool_stops_the_check},
            {"a_problem_longer_than_its_room_stays_inside_it", t_a_problem_longer_than_its_room_stays_inside_it},
            {"a_list_without_a_money_table_stops_the_check", t_a_list_without_a_money_table_stops_the_check},
            {"a_list_without_the_sync_table_stops_the_check", t_a_list_without_the_sync_table_stops_the_check},
            {"no_tables_stop_the_check_as_a_count", t_no_tables_stop_the_check_as_a_count})
