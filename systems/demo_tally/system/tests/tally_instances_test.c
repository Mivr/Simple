#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/system/tally_system.h"

static const ev_instance *instance_named(const char *module_name) {
    const ev_subsystem *subsystem = &tally_system.subsystems[0];
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        if (strcmp(subsystem->instances[index].module->name, module_name) == 0) return &subsystem->instances[index];
    }
    return NULL;
}

static void t_system_is_named_tally_with_one_counts_subsystem(ctest_t *test) {
    CHECK_EQ_STR(test, tally_system.name, "tally");
    CHECK_EQ_U64(test, tally_system.subsystem_count, 1);
    CHECK_EQ_STR(test, tally_system.subsystems[0].name, "counts");
    CHECK(test, tally_system.subsystems[0].catalog == &counts_catalog);
    CHECK_EQ_U64(test, tally_system.subsystems[0].instance_count, 2);
}

static void t_system_has_no_shared_instances_inputs_outlets_or_foreign_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, tally_system.shared_count, 0);
    CHECK_EQ_U64(test, tally_system.input_count, 0);
    CHECK_EQ_U64(test, tally_system.outlet_count, 0);
    CHECK(test, tally_system.foreign == NULL);
}

static void t_step_budget_is_1024_and_inbox_is_empty(ctest_t *test) {
    CHECK_EQ_U64(test, tally_system.step_bytes, 1024);
    CHECK_EQ_U64(test, tally_system.inbox_bytes, 0);
    CHECK_EQ_U64(test, tally_system.inbox_inputs, 0);
}

static void t_counter_instance_state_bytes_equal_module_state_bytes(ctest_t *test) {
    const ev_instance *instance = instance_named(counter_module.name);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK(test, instance->module == &counter_module);
    CHECK_EQ_U64(test, instance->state_bytes, counter_module.state_bytes);
    CHECK_EQ_U64(test, instance->state_bytes, sizeof(counter_state));
}

static void t_roll_instance_state_bytes_equal_module_state_bytes(ctest_t *test) {
    const ev_instance *instance = instance_named(roll_module.name);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK(test, instance->module == &roll_module);
    CHECK_EQ_U64(test, instance->state_bytes, roll_module.state_bytes);
    CHECK_EQ_U64(test, instance->state_bytes, sizeof(roll_state));
}

static void t_counter_instance_starts_from_zero(ctest_t *test) {
    const ev_instance *instance = instance_named(counter_module.name);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK(test, instance->initial == NULL);
    CHECK(test, instance->state != NULL);
    CHECK_EQ_U64(test, instance->bind_count, 0);
}

static void t_roll_instance_initial_label_is_tally_with_module_size(ctest_t *test) {
    const ev_instance *instance = instance_named(roll_module.name);
    const roll_state *initial;
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    initial = instance->initial;
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, instance->state_bytes, roll_module.state_bytes);
    CHECK_EQ_U64(test, initial->label.len, 5);
    CHECK_EQ_MEM(test, initial->label.text, initial->label.len, "tally", 5);
    CHECK(test, initial != instance->state);
}

static void t_instance_state_objects_are_distinct(ctest_t *test) {
    const ev_subsystem *subsystem = &tally_system.subsystems[0];
    CHECK(test, subsystem->instances[0].state != subsystem->instances[1].state);
}

CTEST_SUITE("tally_instances",
            {"system_is_named_tally_with_one_counts_subsystem", t_system_is_named_tally_with_one_counts_subsystem},
            {"system_has_no_shared_instances_inputs_outlets_or_foreign_catalog",
             t_system_has_no_shared_instances_inputs_outlets_or_foreign_catalog},
            {"step_budget_is_1024_and_inbox_is_empty", t_step_budget_is_1024_and_inbox_is_empty},
            {"counter_instance_state_bytes_equal_module_state_bytes",
             t_counter_instance_state_bytes_equal_module_state_bytes},
            {"roll_instance_state_bytes_equal_module_state_bytes",
             t_roll_instance_state_bytes_equal_module_state_bytes},
            {"counter_instance_starts_from_zero", t_counter_instance_starts_from_zero},
            {"roll_instance_initial_label_is_tally_with_module_size",
             t_roll_instance_initial_label_is_tally_with_module_size},
            {"instance_state_objects_are_distinct", t_instance_state_objects_are_distinct})
