#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/system/tally_system.h"
#include "systems/demo_tally/system/tests/served_bench.h"

static served_bench bench;

static const char *const order[] = {"counts.counter", "roll.call", "call.unwrap_2", "declare.rows", "counts.ask",
                                    "counts.view", "counts.members"};

static const ev_instance *declare_instance(void) {
    return &tally_served_system.subsystems[0].instances[3];
}

static void t_tally_served_builds_in_bench_mode(ctest_t *test) {
    served_bench_describe(&bench);
    CHECK_EQ_U64(test, tally_served_bench_build(&bench, &bench.alone, EVWIRE_BENCH), EVPLAN_OK);
    CHECK(test, bench.plan.built);
}

static void t_the_instances_are_in_5_6s_order(ctest_t *test) {
    const ev_subsystem *subsystem = &tally_served_system.subsystems[0];
    CHECK_EQ_U64(test, tally_served_system.subsystem_count, 1);
    CHECK_EQ_STR(test, subsystem->name, "counts");
    CHECK(test, subsystem->catalog == &counts_catalog);
    CHECK_EQ_U64(test, subsystem->instance_count, 7);
    for (uint16_t index = 0; index < subsystem->instance_count && index < 7; index++) {
        CHECK_EQ_STR(test, subsystem->instances[index].module->name, order[index]);
        CHECK_EQ_U64(test, subsystem->instances[index].state_bytes, subsystem->instances[index].module->state_bytes);
    }
    CHECK(test, subsystem->instances[2].module == &call_2_module);
    CHECK(test, subsystem->instances[3].module == &declare_module);
}

static void t_the_served_system_is_declared_as_5_6_gives(ctest_t *test) {
    CHECK_EQ_STR(test, tally_served_system.name, "tally");
    CHECK(test, tally_served_system.foreign == &tally_foreign);
    CHECK_EQ_U64(test, tally_served_system.input_count, 1);
    CHECK_EQ_U64(test, tally_served_system.inputs[0].kind, COUNTS_CLOCK_TICK);
    CHECK_EQ_U64(test, tally_served_system.outlet_count, 1);
    CHECK_EQ_U64(test, tally_served_system.outlets[0].kind, COUNTS_CLOCK_WAKE);
    CHECK(test, tally_served_system.outlets[0].entry == &clock_wake_entry);
    CHECK_EQ_U64(test, tally_served_system.shared_count, 0);
    CHECK_EQ_U64(test, tally_served_system.step_bytes, 524288);
    CHECK_EQ_U64(test, tally_served_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, tally_served_system.inbox_inputs, 2);
}

static void t_the_roll_starts_with_the_label_tally(ctest_t *test) {
    const ev_instance *instance = &tally_served_system.subsystems[0].instances[1];
    const roll_state *initial = instance->initial;
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, initial->label.len, 5);
    CHECK_EQ_MEM(test, initial->label.text, initial->label.len, "tally", 5);
}

static void t_the_initial_table_equals_counts_ask_table(ctest_t *test) {
    const declare_state *initial = declare_instance()->initial;
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK(test, initial->table.tools == counts_ask_table.tools);
    CHECK_EQ_U64(test, initial->table.tool_count, counts_ask_table.tool_count);
    CHECK(test, initial->table.families == counts_ask_table.families);
    CHECK_EQ_U64(test, initial->table.family_count, counts_ask_table.family_count);
    CHECK(test, initial->table.actions == counts_ask_table.actions);
    CHECK_EQ_U64(test, initial->table.action_count, counts_ask_table.action_count);
    CHECK(test, initial->table.server == counts_ask_table.server);
    CHECK(test, initial->table.endpoints == counts_ask_table.endpoints);
    CHECK_EQ_U64(test, initial->table.endpoint_count, counts_ask_table.endpoint_count);
}

static void t_the_merged_tally_system_is_unchanged(ctest_t *test) {
    const ev_subsystem *subsystem = &tally_system.subsystems[0];
    CHECK_EQ_STR(test, tally_system.name, "tally");
    CHECK_EQ_U64(test, tally_system.subsystem_count, 1);
    CHECK_EQ_U64(test, subsystem->instance_count, 2);
    CHECK(test, subsystem->instances[0].module == &counter_module);
    CHECK(test, subsystem->instances[1].module == &roll_module);
    CHECK(test, tally_system.foreign == NULL);
    CHECK_EQ_U64(test, tally_system.input_count, 0);
    CHECK_EQ_U64(test, tally_system.step_bytes, 1024);
    CHECK_EQ_U64(test, tally_system.inbox_bytes, 0);
    CHECK_EQ_U64(test, tally_system.inbox_inputs, 0);
    CHECK(test, subsystem->instances[0].state != tally_served_system.subsystems[0].instances[0].state);
}

CTEST_SUITE("tally_served",
            {"tally_served_builds_in_bench_mode", t_tally_served_builds_in_bench_mode},
            {"the_instances_are_in_5_6s_order", t_the_instances_are_in_5_6s_order},
            {"the_served_system_is_declared_as_5_6_gives", t_the_served_system_is_declared_as_5_6_gives},
            {"the_roll_starts_with_the_label_tally", t_the_roll_starts_with_the_label_tally},
            {"the_initial_table_equals_counts_ask_table", t_the_initial_table_equals_counts_ask_table},
            {"the_merged_tally_system_is_unchanged", t_the_merged_tally_system_is_unchanged})
