#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_tools.h"
#include "systems/venue/system/venue_system.h"

static const declare_state *initial_of(const ev_subsystem *subsystem) {
    return subsystem->instances[3 + (subsystem->instance_count - 5)].initial;
}

static void check_table(ctest_t *test, const declare_state *initial, const declare_table *table) {
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK(test, initial->table.tools == table->tools);
    CHECK_EQ_U64(test, initial->table.tool_count, table->tool_count);
    CHECK(test, initial->table.families == table->families);
    CHECK_EQ_U64(test, initial->table.family_count, table->family_count);
    CHECK(test, initial->table.actions == table->actions);
    CHECK_EQ_U64(test, initial->table.action_count, table->action_count);
    CHECK(test, initial->table.server == table->server);
    CHECK(test, initial->table.endpoints == table->endpoints);
    CHECK_EQ_U64(test, initial->table.endpoint_count, table->endpoint_count);
}

static void t_the_initial_table_equals_people_table(ctest_t *test) {
    check_table(test, initial_of(&venue_system.subsystems[1]), &people_table);
    CHECK_EQ_U64(test, people_table.tool_count, PEOPLE_TOOLS);
}

static void t_the_initial_table_equals_reservations_tool_table(ctest_t *test) {
    check_table(test, initial_of(&venue_system.subsystems[2]), &reservations_tool_table);
    CHECK_EQ_U64(test, reservations_tool_table.tool_count, RESERVATIONS_TOOLS);
}

static void t_the_tables_hold_tools_only(ctest_t *test) {
    const declare_state *people = initial_of(&venue_system.subsystems[1]);
    const declare_state *reservations = initial_of(&venue_system.subsystems[2]);
    CHECK(test, people != NULL && reservations != NULL);
    if (people == NULL || reservations == NULL) return;
    CHECK_EQ_U64(test, people->table.family_count + people->table.action_count + people->table.endpoint_count, 0);
    CHECK_EQ_U64(test, reservations->table.family_count + reservations->table.action_count + reservations->table.endpoint_count, 0);
    CHECK(test, people->table.server == NULL && reservations->table.server == NULL);
}

static void t_the_own_address_of_each_initial_is_its_slot(ctest_t *test) {
    const declare_state *people = initial_of(&venue_system.subsystems[1]);
    const declare_state *reservations = initial_of(&venue_system.subsystems[2]);
    CHECK(test, people != NULL && reservations != NULL);
    if (people == NULL || reservations == NULL) return;
    CHECK_EQ_U64(test, people->progress.own.system, VENUE_SYSTEM_NUMBER);
    CHECK_EQ_U64(test, people->progress.own.slot, VENUE_PEOPLE_SLOT);
    CHECK_EQ_U64(test, reservations->progress.own.system, VENUE_SYSTEM_NUMBER);
    CHECK_EQ_U64(test, reservations->progress.own.slot, VENUE_RESERVATIONS_SLOT);
}

CTEST_SUITE("venue_initial",
            {"the_initial_table_equals_people_table", t_the_initial_table_equals_people_table},
            {"the_initial_table_equals_reservations_tool_table", t_the_initial_table_equals_reservations_tool_table},
            {"the_tables_hold_tools_only", t_the_tables_hold_tools_only},
            {"the_own_address_of_each_initial_is_its_slot", t_the_own_address_of_each_initial_is_its_slot})
