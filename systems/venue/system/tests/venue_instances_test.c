#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/people/people_ask/people_ask.h"
#include "systems/venue/people/people_view/people_view.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/reservations_ask/reservations_ask.h"
#include "systems/venue/reservations/reservations_view/reservations_view.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/reservations/resv_change/resv_change.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/system/venue_system.h"

static const char *const people_order[] = {"people.people", "people.ask", "people.view", "declare.rows", "call.unwrap_1"};

static const char *const reservations_order[] = {"reservations.resv", "reservations.change", "reservations.ask",
                                                 "reservations.view", "declare.rows", "call.unwrap_1"};

static void check_instances(ctest_t *test, const ev_subsystem *subsystem, const char *const *order, uint16_t count) {
    CHECK_EQ_U64(test, subsystem->instance_count, count);
    for (uint16_t index = 0; index < subsystem->instance_count && index < count; index++) {
        CHECK_EQ_STR(test, subsystem->instances[index].module->name, order[index]);
        CHECK_EQ_U64(test, subsystem->instances[index].state_bytes, subsystem->instances[index].module->state_bytes);
        CHECK_EQ_U64(test, subsystem->instances[index].state != NULL, subsystem->instances[index].state_bytes != 0);
    }
}

static void t_the_system_has_three_subsystems_in_slot_order(ctest_t *test) {
    CHECK_EQ_STR(test, venue_system.name, "venue");
    CHECK_EQ_U64(test, venue_system.subsystem_count, 3);
    CHECK_EQ_STR(test, venue_system.subsystems[0].name, "calendar");
    CHECK_EQ_STR(test, venue_system.subsystems[1].name, "people");
    CHECK_EQ_STR(test, venue_system.subsystems[2].name, "reservations");
    CHECK(test, venue_system.subsystems[0].catalog == &calendar_catalog);
    CHECK(test, venue_system.subsystems[1].catalog == &people_catalog);
    CHECK(test, venue_system.subsystems[2].catalog == &reservations_catalog);
    CHECK_EQ_U64(test, VENUE_CALENDAR_SLOT, 1);
    CHECK_EQ_U64(test, VENUE_PEOPLE_SLOT, 2);
    CHECK_EQ_U64(test, VENUE_RESERVATIONS_SLOT, 3);
}

static void t_the_calendar_subsystem_has_no_instance(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.subsystems[0].instance_count, 0);
    CHECK(test, venue_system.subsystems[0].instances == NULL);
}

static void t_the_people_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &venue_system.subsystems[1];
    check_instances(test, subsystem, people_order, VENUE_PEOPLE_INSTANCES);
    CHECK(test, subsystem->instances[0].module == &people_module);
    CHECK(test, subsystem->instances[1].module == &people_ask_module);
    CHECK(test, subsystem->instances[2].module == &people_view_module);
    CHECK(test, subsystem->instances[3].module == &declare_module);
    CHECK(test, subsystem->instances[4].module == &call_module);
}

static void t_the_reservations_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &venue_system.subsystems[2];
    check_instances(test, subsystem, reservations_order, VENUE_RESERVATIONS_INSTANCES);
    CHECK(test, subsystem->instances[0].module == &resv_module);
    CHECK(test, subsystem->instances[1].module == &resv_change_module);
    CHECK(test, subsystem->instances[2].module == &reservations_ask_module);
    CHECK(test, subsystem->instances[3].module == &reservations_view_module);
    CHECK(test, subsystem->instances[4].module == &declare_module);
    CHECK(test, subsystem->instances[5].module == &call_module);
}

static void t_the_shared_instances_are_calendar_then_people(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.shared_count, VENUE_SHARED_INSTANCES);
    CHECK(test, venue_system.shared[0].module == &venue_calendar_module);
    CHECK(test, venue_system.shared[1].module == &venue_people_module);
    for (uint16_t index = 0; index < venue_system.shared_count; index++) {
        CHECK_EQ_U64(test, venue_system.shared[index].state_bytes, venue_system.shared[index].module->state_bytes);
        CHECK(test, venue_system.shared[index].state != NULL);
    }
}

static void t_the_inputs_are_the_ticks_of_people_and_reservations_only(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.input_count, 2);
    CHECK_EQ_U64(test, venue_system.inputs[0].kind, PEOPLE_CLOCK_TICK);
    CHECK_EQ_U64(test, venue_system.inputs[1].kind, RESERVATIONS_CLOCK_TICK);
    CHECK(test, venue_system.inputs[0].entry == &clock_tick_entry);
    CHECK(test, venue_system.inputs[1].entry == &clock_tick_entry);
    CHECK_EQ_U64(test, venue_system.outlet_count, 0);
}

static void t_the_budgets_are_4_8s_with_the_measured_step(ctest_t *test) {
    CHECK(test, venue_system.foreign == &venue_foreign);
    CHECK_EQ_U64(test, venue_system.step_bytes, 1048576);
    CHECK_EQ_U64(test, venue_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, venue_system.inbox_inputs, 4);
}

static uint32_t largest_scratch(const ev_subsystem *subsystem, uint32_t largest) {
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        uint32_t bytes = subsystem->instances[index].module->scratch_bytes;
        if (bytes > largest) largest = bytes;
    }
    return largest;
}

static void t_the_scratch_is_the_largest_need_of_any_module(ctest_t *test) {
    uint32_t largest = 0;
    for (uint16_t index = 0; index < venue_system.subsystem_count; index++) {
        largest = largest_scratch(&venue_system.subsystems[index], largest);
    }
    CHECK_EQ_U64(test, largest, VENUE_SCRATCH_BYTES);
    CHECK(test, reservations_view_module.scratch_bytes == 223296u);
    CHECK(test, VENUE_SCRATCH_BYTES >= reservations_view_module.scratch_bytes);
}

CTEST_SUITE("venue_instances",
            {"the_system_has_three_subsystems_in_slot_order", t_the_system_has_three_subsystems_in_slot_order},
            {"the_calendar_subsystem_has_no_instance", t_the_calendar_subsystem_has_no_instance},
            {"the_people_instances_are_in_order", t_the_people_instances_are_in_order},
            {"the_reservations_instances_are_in_order", t_the_reservations_instances_are_in_order},
            {"the_shared_instances_are_calendar_then_people", t_the_shared_instances_are_calendar_then_people},
            {"the_inputs_are_the_ticks_of_people_and_reservations_only",
             t_the_inputs_are_the_ticks_of_people_and_reservations_only},
            {"the_budgets_are_4_8s_with_the_measured_step", t_the_budgets_are_4_8s_with_the_measured_step},
            {"the_scratch_is_the_largest_need_of_any_module", t_the_scratch_is_the_largest_need_of_any_module})
