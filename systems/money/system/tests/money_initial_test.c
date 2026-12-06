#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/system/money_system.h"

static const declare_state *initial_of(uint16_t subsystem_index) {
    const ev_subsystem *subsystem = &money_system.subsystems[subsystem_index];
    return subsystem->instances[subsystem->instance_count - 2].initial;
}

static void check_table(ctest_t *test, uint16_t subsystem_index, const declare_table *table, uint16_t tools) {
    const declare_state *initial = initial_of(subsystem_index);
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK(test, initial->table.tools == table->tools);
    CHECK_EQ_U64(test, initial->table.tool_count, table->tool_count);
    CHECK_EQ_U64(test, table->tool_count, tools);
    CHECK(test, initial->table.families == table->families);
    CHECK(test, initial->table.actions == table->actions);
    CHECK(test, initial->table.server == table->server);
    CHECK(test, initial->table.endpoints == table->endpoints);
}

static void t_the_initial_table_equals_money_table(ctest_t *test) {
    check_table(test, 0, &money_table, MONEY_TOOLS);
}

static void t_the_initial_table_equals_pos_table(ctest_t *test) {
    check_table(test, 1, &pos_table, POS_TOOLS);
}

static void t_the_initial_table_equals_bank_table(ctest_t *test) {
    check_table(test, 2, &bank_table, BANK_TOOLS);
}

static void t_the_initial_table_equals_invoices_table(ctest_t *test) {
    check_table(test, 3, &invoices_table, INVOICES_TOOLS);
}

static void t_the_initial_table_equals_books_table(ctest_t *test) {
    check_table(test, 4, &books_table, BOOKS_TOOLS);
}

static void t_the_tables_hold_tools_only(ctest_t *test) {
    for (uint16_t index = 0; index < money_system.subsystem_count; index++) {
        const declare_state *initial = initial_of(index);
        CHECK(test, initial != NULL);
        if (initial == NULL) continue;
        CHECK_EQ_U64(test, initial->table.family_count + initial->table.action_count + initial->table.endpoint_count, 0);
        CHECK(test, initial->table.server == NULL);
    }
}

static void t_the_own_addresses_of_the_initials_are_the_slots(ctest_t *test) {
    const uint16_t slots[] = {MONEY_MONEY_SLOT, MONEY_POS_SLOT, MONEY_BANK_SLOT, MONEY_INVOICES_SLOT, MONEY_BOOKS_SLOT};
    for (uint16_t index = 0; index < money_system.subsystem_count && index < 5; index++) {
        const declare_state *initial = initial_of(index);
        CHECK(test, initial != NULL);
        if (initial == NULL) continue;
        CHECK_EQ_U64(test, initial->progress.own.system, MONEY_SYSTEM_NUMBER);
        CHECK_EQ_U64(test, initial->progress.own.slot, slots[index]);
    }
}

static void t_the_other_instances_have_no_initial(ctest_t *test) {
    for (uint16_t sub = 0; sub < money_system.subsystem_count; sub++) {
        const ev_subsystem *subsystem = &money_system.subsystems[sub];
        for (uint16_t index = 0; index < subsystem->instance_count; index++) {
            CHECK_EQ_U64(test, subsystem->instances[index].initial != NULL, index + 2u == subsystem->instance_count);
        }
    }
    for (uint16_t index = 0; index < money_system.shared_count; index++) CHECK(test, money_system.shared[index].initial == NULL);
}

CTEST_SUITE("money_initial",
            {"the_initial_table_equals_money_table", t_the_initial_table_equals_money_table},
            {"the_initial_table_equals_pos_table", t_the_initial_table_equals_pos_table},
            {"the_initial_table_equals_bank_table", t_the_initial_table_equals_bank_table},
            {"the_initial_table_equals_invoices_table", t_the_initial_table_equals_invoices_table},
            {"the_initial_table_equals_books_table", t_the_initial_table_equals_books_table},
            {"the_tables_hold_tools_only", t_the_tables_hold_tools_only},
            {"the_own_addresses_of_the_initials_are_the_slots", t_the_own_addresses_of_the_initials_are_the_slots},
            {"the_other_instances_have_no_initial", t_the_other_instances_have_no_initial})
