#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"

static const ev_instance *instance_named(const char *module_name) {
    const ev_subsystem *subsystem = &kiosk_system.subsystems[0];
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        if (strcmp(subsystem->instances[index].module->name, module_name) == 0) return &subsystem->instances[index];
    }
    return NULL;
}

static uint32_t largest_ask_entry_bytes(void) {
    uint32_t payload = desk_ask_entry.fixed_bytes + desk_ask_entry.tail_max_bytes;
    return EV_INBOX_ENTRY_OVERHEAD + ((payload + 7u) / 8u) * 8u;
}

static void t_system_is_named_kiosk_with_one_desk_subsystem(ctest_t *test) {
    CHECK_EQ_STR(test, kiosk_system.name, "kiosk");
    CHECK_EQ_U64(test, kiosk_system.subsystem_count, 1);
    CHECK_EQ_STR(test, kiosk_system.subsystems[0].name, "desk");
    CHECK(test, kiosk_system.subsystems[0].catalog == &desk_catalog);
    CHECK_EQ_U64(test, kiosk_system.subsystems[0].instance_count, 2);
    CHECK_EQ_U64(test, kiosk_system.shared_count, 0);
}

static void t_foreign_catalog_is_kiosk_foreign(ctest_t *test) {
    CHECK(test, kiosk_system.foreign == &kiosk_foreign);
}

static void t_desk_instance_state_bytes_equal_module_state_bytes(ctest_t *test) {
    const ev_instance *instance = instance_named(desk_module.name);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK(test, instance->module == &desk_module);
    CHECK_EQ_U64(test, instance->state_bytes, desk_module.state_bytes);
    CHECK_EQ_U64(test, instance->state_bytes, sizeof(desk_state));
}

static void t_roll_instance_state_bytes_equal_module_state_bytes(ctest_t *test) {
    const ev_instance *instance = instance_named(roll_module.name);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK(test, instance->module == &roll_module);
    CHECK_EQ_U64(test, instance->state_bytes, roll_module.state_bytes);
    CHECK_EQ_U64(test, instance->state_bytes, sizeof(roll_state));
}

static void t_desk_instance_starts_from_zero(ctest_t *test) {
    const ev_instance *instance = instance_named(desk_module.name);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK(test, instance->initial == NULL);
    CHECK(test, instance->state != NULL);
    CHECK_EQ_U64(test, instance->bind_count, 0);
}

static void t_roll_instance_initial_label_is_kiosk_desk(ctest_t *test) {
    const ev_instance *instance = instance_named(roll_module.name);
    const roll_state *initial;
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    initial = instance->initial;
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, initial->label.len, 10);
    CHECK_EQ_MEM(test, initial->label.text, initial->label.len, "kiosk desk", 10);
    CHECK(test, initial != instance->state);
}

static void t_instance_state_objects_are_distinct(ctest_t *test) {
    const ev_subsystem *subsystem = &kiosk_system.subsystems[0];
    CHECK(test, subsystem->instances[0].state != subsystem->instances[1].state);
}

static void t_input_is_desk_ask_with_its_entry(ctest_t *test) {
    CHECK_EQ_U64(test, kiosk_system.input_count, 1);
    CHECK_EQ_U64(test, kiosk_system.inputs[0].kind, DESK_ASK);
    CHECK(test, kiosk_system.inputs[0].entry == &desk_ask_entry);
}

static void t_outlet_is_desk_answer_with_its_entry(ctest_t *test) {
    CHECK_EQ_U64(test, kiosk_system.outlet_count, 1);
    CHECK_EQ_U64(test, kiosk_system.outlets[0].kind, DESK_ANSWER);
    CHECK(test, kiosk_system.outlets[0].entry == &desk_answer_entry);
}

static void t_step_budget_is_1024(ctest_t *test) {
    CHECK_EQ_U64(test, kiosk_system.step_bytes, 1024);
}

static void t_inbox_holds_64_asks_of_the_largest_size_the_catalog_allows(ctest_t *test) {
    CHECK_EQ_U64(test, largest_ask_entry_bytes(), 56);
    CHECK_EQ_U64(test, kiosk_system.inbox_inputs, 64);
    CHECK_EQ_U64(test, kiosk_system.inbox_bytes, 8192);
    CHECK(test, kiosk_system.inbox_bytes >= kiosk_system.inbox_inputs * largest_ask_entry_bytes());
}

CTEST_SUITE("kiosk_instances",
            {"system_is_named_kiosk_with_one_desk_subsystem", t_system_is_named_kiosk_with_one_desk_subsystem},
            {"foreign_catalog_is_kiosk_foreign", t_foreign_catalog_is_kiosk_foreign},
            {"desk_instance_state_bytes_equal_module_state_bytes",
             t_desk_instance_state_bytes_equal_module_state_bytes},
            {"roll_instance_state_bytes_equal_module_state_bytes",
             t_roll_instance_state_bytes_equal_module_state_bytes},
            {"desk_instance_starts_from_zero", t_desk_instance_starts_from_zero},
            {"roll_instance_initial_label_is_kiosk_desk", t_roll_instance_initial_label_is_kiosk_desk},
            {"instance_state_objects_are_distinct", t_instance_state_objects_are_distinct},
            {"input_is_desk_ask_with_its_entry", t_input_is_desk_ask_with_its_entry},
            {"outlet_is_desk_answer_with_its_entry", t_outlet_is_desk_answer_with_its_entry},
            {"step_budget_is_1024", t_step_budget_is_1024},
            {"inbox_holds_64_asks_of_the_largest_size_the_catalog_allows",
             t_inbox_holds_64_asks_of_the_largest_size_the_catalog_allows})
