#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/venue/calendar/cal/cal.h"
#include "systems/venue/calendar/calendar_ask/calendar_ask.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/feedback_ask/feedback_ask.h"
#include "systems/venue/feedback/feedback_view/feedback_view.h"
#include "systems/venue/feedback/requests/requests.h"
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
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/ask_labour/ask_labour.h"
#include "systems/venue/staff/ask_shifts/ask_shifts.h"
#include "systems/venue/staff/assign/assign.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "systems/venue/staff/view_records/view_records.h"
#include "systems/venue/staff/view_report/view_report.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"
#include "systems/venue/system/venue_system.h"

static const char *const calendar_order[] = {"calendar.cal", "calendar.ask", "calendar.view", "declare.rows", "call.unwrap_1"};

static const char *const people_order[] = {"people.people", "people.ask", "people.view", "declare.rows", "call.unwrap_1"};

static const char *const reservations_order[] = {"reservations.resv", "reservations.change", "reservations.ask",
                                                 "reservations.view", "declare.rows", "call.unwrap_1"};

static const char *const staff_order[] = {"staff.shifts", "staff.assign", "staff.contracts", "staff.labourwatch",
                                          "staff.ask_shifts", "staff.ask_labour", "staff.view_shifts",
                                          "staff.view_report", "staff.view_records", "declare.rows", "call.unwrap_1"};

static const char *const feedback_order[] = {"feedback.requests", "feedback.ask", "feedback.view", "declare.rows",
                                             "call.unwrap_1"};

static void check_instances(ctest_t *test, const ev_subsystem *subsystem, const char *const *order, uint16_t count) {
    CHECK_EQ_U64(test, subsystem->instance_count, count);
    for (uint16_t index = 0; index < subsystem->instance_count && index < count; index++) {
        CHECK_EQ_STR(test, subsystem->instances[index].module->name, order[index]);
        CHECK_EQ_U64(test, subsystem->instances[index].state_bytes, subsystem->instances[index].module->state_bytes);
        CHECK_EQ_U64(test, subsystem->instances[index].state != NULL, subsystem->instances[index].state_bytes != 0);
    }
}

static void t_the_system_has_five_subsystems_in_slot_order(ctest_t *test) {
    CHECK_EQ_STR(test, venue_system.name, "venue");
    CHECK_EQ_U64(test, venue_system.subsystem_count, 5);
    CHECK_EQ_STR(test, venue_system.subsystems[0].name, "calendar");
    CHECK_EQ_STR(test, venue_system.subsystems[1].name, "people");
    CHECK_EQ_STR(test, venue_system.subsystems[2].name, "reservations");
    CHECK_EQ_STR(test, venue_system.subsystems[3].name, "staff");
    CHECK_EQ_STR(test, venue_system.subsystems[4].name, "feedback");
    CHECK(test, venue_system.subsystems[0].catalog == &calendar_catalog);
    CHECK(test, venue_system.subsystems[1].catalog == &people_catalog);
    CHECK(test, venue_system.subsystems[2].catalog == &reservations_catalog);
    CHECK(test, venue_system.subsystems[3].catalog == &staff_catalog);
    CHECK(test, venue_system.subsystems[4].catalog == &feedback_catalog);
}

static void t_the_slots_are_the_positions_of_the_subsystems(ctest_t *test) {
    CHECK_EQ_U64(test, VENUE_CALENDAR_SLOT, 1);
    CHECK_EQ_U64(test, VENUE_PEOPLE_SLOT, 2);
    CHECK_EQ_U64(test, VENUE_RESERVATIONS_SLOT, 3);
    CHECK_EQ_U64(test, VENUE_STAFF_SLOT, 4);
    CHECK_EQ_U64(test, VENUE_FEEDBACK_SLOT, 5);
}

static void t_the_calendar_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &venue_system.subsystems[0];
    check_instances(test, subsystem, calendar_order, VENUE_CALENDAR_INSTANCES);
    CHECK(test, subsystem->instances[0].module == &cal_module);
    CHECK(test, subsystem->instances[1].module == &calendar_ask_module);
    CHECK(test, subsystem->instances[2].module == &calendar_view_module);
    CHECK(test, subsystem->instances[3].module == &declare_module);
    CHECK(test, subsystem->instances[4].module == &call_module);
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

static void t_the_staff_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &venue_system.subsystems[3];
    check_instances(test, subsystem, staff_order, VENUE_STAFF_INSTANCES);
    CHECK(test, subsystem->instances[0].module == &shifts_module);
    CHECK(test, subsystem->instances[1].module == &assign_module);
    CHECK(test, subsystem->instances[2].module == &contracts_module);
    CHECK(test, subsystem->instances[3].module == &labourwatch_module);
    CHECK(test, subsystem->instances[4].module == &ask_shifts_module);
    CHECK(test, subsystem->instances[5].module == &ask_labour_module);
    CHECK(test, subsystem->instances[6].module == &view_shifts_module);
    CHECK(test, subsystem->instances[7].module == &view_report_module);
    CHECK(test, subsystem->instances[8].module == &view_records_module);
    CHECK(test, subsystem->instances[9].module == &declare_module);
    CHECK(test, subsystem->instances[10].module == &call_module);
}

static void t_the_feedback_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &venue_system.subsystems[4];
    check_instances(test, subsystem, feedback_order, VENUE_FEEDBACK_INSTANCES);
    CHECK(test, subsystem->instances[0].module == &requests_module);
    CHECK(test, subsystem->instances[1].module == &feedback_ask_module);
    CHECK(test, subsystem->instances[2].module == &feedback_view_module);
    CHECK(test, subsystem->instances[3].module == &declare_module);
    CHECK(test, subsystem->instances[4].module == &call_module);
}

static void t_the_shared_instances_are_calendar_people_money(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.shared_count, VENUE_SHARED_INSTANCES);
    CHECK(test, venue_system.shared[0].module == &venue_calendar_module);
    CHECK(test, venue_system.shared[1].module == &venue_people_module);
    CHECK(test, venue_system.shared[2].module == &venue_money_module);
    for (uint16_t index = 0; index < venue_system.shared_count; index++) {
        CHECK_EQ_U64(test, venue_system.shared[index].state_bytes, venue_system.shared[index].module->state_bytes);
        CHECK(test, venue_system.shared[index].state != NULL);
    }
}

static void t_the_inputs_are_the_ticks_of_the_five_subsystems(ctest_t *test) {
    const uint16_t ticks[] = {CALENDAR_CLOCK_TICK, PEOPLE_CLOCK_TICK, RESERVATIONS_CLOCK_TICK, STAFF_CLOCK_TICK,
                              FEEDBACK_CLOCK_TICK};
    CHECK_EQ_U64(test, venue_system.input_count, 5);
    for (uint16_t index = 0; index < venue_system.input_count && index < 5; index++) {
        CHECK_EQ_U64(test, venue_system.inputs[index].kind, ticks[index]);
        CHECK(test, venue_system.inputs[index].entry == &clock_tick_entry);
    }
    CHECK_EQ_U64(test, venue_system.outlet_count, 0);
}

static void t_every_subsystem_has_the_generic_instances_of_a_tick(ctest_t *test) {
    for (uint16_t index = 0; index < venue_system.subsystem_count; index++) {
        const ev_subsystem *subsystem = &venue_system.subsystems[index];
        CHECK_EQ_STR(test, subsystem->instances[subsystem->instance_count - 2].module->name, "declare.rows");
        CHECK_EQ_STR(test, subsystem->instances[subsystem->instance_count - 1].module->name, "call.unwrap_1");
    }
}

static void t_the_budgets_are_4_8s(ctest_t *test) {
    CHECK(test, venue_system.foreign == &venue_foreign);
    CHECK_EQ_U64(test, venue_system.step_bytes, 4194304);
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
    CHECK(test, ask_shifts_module.scratch_bytes == 266240u);
    CHECK(test, ask_labour_module.scratch_bytes == 266240u);
    CHECK(test, feedback_ask_module.scratch_bytes == 266240u);
    CHECK(test, calendar_ask_module.scratch_bytes == 266240u);
    CHECK(test, VENUE_SCRATCH_BYTES >= reservations_view_module.scratch_bytes);
}

CTEST_SUITE("venue_instances",
            {"the_system_has_five_subsystems_in_slot_order", t_the_system_has_five_subsystems_in_slot_order},
            {"the_slots_are_the_positions_of_the_subsystems", t_the_slots_are_the_positions_of_the_subsystems},
            {"the_calendar_instances_are_in_order", t_the_calendar_instances_are_in_order},
            {"the_people_instances_are_in_order", t_the_people_instances_are_in_order},
            {"the_reservations_instances_are_in_order", t_the_reservations_instances_are_in_order},
            {"the_staff_instances_are_in_order", t_the_staff_instances_are_in_order},
            {"the_feedback_instances_are_in_order", t_the_feedback_instances_are_in_order},
            {"the_shared_instances_are_calendar_people_money", t_the_shared_instances_are_calendar_people_money},
            {"the_inputs_are_the_ticks_of_the_five_subsystems", t_the_inputs_are_the_ticks_of_the_five_subsystems},
            {"every_subsystem_has_the_generic_instances_of_a_tick", t_every_subsystem_has_the_generic_instances_of_a_tick},
            {"the_budgets_are_4_8s", t_the_budgets_are_4_8s},
            {"the_scratch_is_the_largest_need_of_any_module", t_the_scratch_is_the_largest_need_of_any_module})
