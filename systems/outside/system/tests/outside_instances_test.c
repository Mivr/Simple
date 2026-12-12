#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/d1/d1_request/d1_request.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_menu/icash_parse_menu.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/icash/icash_request/icash_request.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_status/outside_status.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/sync_ask/sync_ask.h"
#include "systems/outside/sync/sync_view/sync_view.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_request/viva_request.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

static const char *const icash_order[] = {"icash.sync", "icash.request", "icash.parse_menu", "icash.parse_receipts",
                                          "outcall.queue"};

static const char *const d1_order[] = {"d1.sync", "d1.request", "d1.parse", "outcall.queue"};

static const char *const viva_order[] = {"viva.sync", "viva.request", "viva.parse", "outcall.queue"};

static const char *const sync_order[] = {"sync.ask", "sync.view", "declare.rows", "call.unwrap_3"};

static void check_instances(ctest_t *test, const ev_subsystem *subsystem, const char *const *order, uint16_t count) {
    CHECK_EQ_U64(test, subsystem->instance_count, count);
    for (uint16_t index = 0; index < subsystem->instance_count && index < count; index++) {
        CHECK_EQ_STR(test, subsystem->instances[index].module->name, order[index]);
        CHECK_EQ_U64(test, subsystem->instances[index].state_bytes, subsystem->instances[index].module->state_bytes);
        CHECK_EQ_U64(test, subsystem->instances[index].state != NULL, subsystem->instances[index].state_bytes != 0);
    }
}

static void check_modules(ctest_t *test, const ev_subsystem *subsystem, const ev_module *const *expected, uint16_t count) {
    for (uint16_t index = 0; index < subsystem->instance_count && index < count; index++) {
        CHECK(test, subsystem->instances[index].module == expected[index]);
    }
}

static void t_the_system_has_four_subsystems_in_slot_order(ctest_t *test) {
    CHECK_EQ_STR(test, outside_system.name, "outside");
    CHECK_EQ_U64(test, outside_system.subsystem_count, 4);
    CHECK_EQ_STR(test, outside_system.subsystems[0].name, "icash");
    CHECK_EQ_STR(test, outside_system.subsystems[1].name, "d1");
    CHECK_EQ_STR(test, outside_system.subsystems[2].name, "viva");
    CHECK_EQ_STR(test, outside_system.subsystems[3].name, "sync");
    CHECK(test, outside_system.subsystems[0].catalog == &icash_catalog);
    CHECK(test, outside_system.subsystems[1].catalog == &d1_catalog);
    CHECK(test, outside_system.subsystems[2].catalog == &viva_catalog);
    CHECK(test, outside_system.subsystems[3].catalog == &sync_catalog);
}

static void t_the_slots_are_the_positions_of_the_subsystems(ctest_t *test) {
    CHECK_EQ_U64(test, OUTSIDE_SYSTEM_NUMBER, 3);
    CHECK_EQ_U64(test, OUTSIDE_ICASH_SLOT, 1);
    CHECK_EQ_U64(test, OUTSIDE_D1_SLOT, 2);
    CHECK_EQ_U64(test, OUTSIDE_VIVA_SLOT, 3);
    CHECK_EQ_U64(test, OUTSIDE_SYNC_SLOT, 4);
    for (uint16_t index = 0; index < outside_system.subsystem_count; index++) {
        CHECK_EQ_U64(test, outside_system.subsystems[index].catalog->scope, index + 1u);
    }
}

static void t_the_icash_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &outside_system.subsystems[0];
    const ev_module *const expected[] = {&icash_sync_module, &icash_request_module, &icash_parse_menu_module,
                                         &icash_parse_receipts_module, &outcall_module};
    check_instances(test, subsystem, icash_order, OUTSIDE_ICASH_INSTANCES);
    check_modules(test, subsystem, expected, OUTSIDE_ICASH_INSTANCES);
}

static void t_the_d1_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &outside_system.subsystems[1];
    const ev_module *const expected[] = {&d1_sync_module, &d1_request_module, &d1_parse_module, &outcall_module};
    check_instances(test, subsystem, d1_order, OUTSIDE_D1_INSTANCES);
    check_modules(test, subsystem, expected, OUTSIDE_D1_INSTANCES);
}

static void t_the_viva_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &outside_system.subsystems[2];
    const ev_module *const expected[] = {&viva_sync_module, &viva_request_module, &viva_parse_module, &outcall_module};
    check_instances(test, subsystem, viva_order, OUTSIDE_VIVA_INSTANCES);
    check_modules(test, subsystem, expected, OUTSIDE_VIVA_INSTANCES);
}

static void t_the_sync_instances_are_in_order(ctest_t *test) {
    const ev_subsystem *subsystem = &outside_system.subsystems[3];
    const ev_module *const expected[] = {&sync_ask_module, &sync_view_module, &declare_module, &call_3_module};
    check_instances(test, subsystem, sync_order, OUTSIDE_SYNC_INSTANCES);
    check_modules(test, subsystem, expected, OUTSIDE_SYNC_INSTANCES);
}

static void t_the_shared_instances_are_venue_money_status(ctest_t *test) {
    CHECK_EQ_U64(test, outside_system.shared_count, OUTSIDE_SHARED_INSTANCES);
    CHECK(test, outside_system.shared[0].module == &outside_venue_module);
    CHECK(test, outside_system.shared[1].module == &outside_money_module);
    CHECK(test, outside_system.shared[2].module == &outside_status_module);
    for (uint16_t index = 0; index < outside_system.shared_count; index++) {
        CHECK_EQ_U64(test, outside_system.shared[index].state_bytes, outside_system.shared[index].module->state_bytes);
        CHECK(test, outside_system.shared[index].state != NULL);
    }
}

static void t_the_state_sizes_are_those_of_the_modules(ctest_t *test) {
    CHECK_EQ_U64(test, outside_venue_module.state_bytes, 520752);
    CHECK_EQ_U64(test, outside_money_module.state_bytes, 248784);
    CHECK_EQ_U64(test, outside_status_module.state_bytes, 160);
    CHECK_EQ_U64(test, icash_sync_module.state_bytes, 4536);
    CHECK_EQ_U64(test, d1_sync_module.state_bytes, 600);
    CHECK_EQ_U64(test, viva_sync_module.state_bytes, 552);
    CHECK_EQ_U64(test, outcall_module.state_bytes, 1656);
    CHECK_EQ_U64(test, d1_request_module.state_bytes + viva_request_module.state_bytes + sync_ask_module.state_bytes, 0);
}

static void t_the_inputs_are_ticks_answers_blob_notices_and_settings(ctest_t *test) {
    const uint16_t kinds[] = {ICASH_CLOCK_TICK, D1_CLOCK_TICK, VIVA_CLOCK_TICK, SYNC_CLOCK_TICK, ICASH_OUTCALL_ANSWERED,
                              D1_OUTCALL_ANSWERED, VIVA_OUTCALL_ANSWERED, ICASH_IO_BLOB_STORED, D1_IO_BLOB_STORED,
                              VIVA_IO_BLOB_STORED, 4114, 8207, 12304, 12305};
    CHECK_EQ_U64(test, OUTSIDE_INPUT_COUNT, 14);
    CHECK_EQ_U64(test, outside_system.input_count, OUTSIDE_INPUT_COUNT);
    for (uint16_t index = 0; index < outside_system.input_count && index < OUTSIDE_INPUT_COUNT; index++) {
        CHECK_EQ_U64(test, outside_system.inputs[index].kind, kinds[index]);
        CHECK(test, outside_system.inputs[index].entry != NULL);
    }
    CHECK(test, outside_system.inputs[0].entry == &clock_tick_entry);
    CHECK(test, outside_system.inputs[4].entry == &outcall_answered_entry);
    CHECK(test, outside_system.inputs[9].entry == &io_blob_stored_entry);
}

static void t_the_last_inputs_are_the_venue_settings(ctest_t *test) {
    CHECK_EQ_U64(test, outside_system.input_count, 14);
    CHECK(test, outside_system.inputs[10].entry == &icash_tills_set_entry);
    CHECK(test, outside_system.inputs[11].entry == &d1_brands_set_entry);
    CHECK(test, outside_system.inputs[12].entry == &viva_config_set_entry);
    CHECK(test, outside_system.inputs[13].entry == &viva_account_set_entry);
}

static void t_the_outlets_are_the_three_requests_and_the_four_wakes(ctest_t *test) {
    const uint16_t kinds[] = {ICASH_OUTCALL_REQUEST, D1_OUTCALL_REQUEST, VIVA_OUTCALL_REQUEST, ICASH_CLOCK_WAKE,
                              D1_CLOCK_WAKE,         VIVA_CLOCK_WAKE,    SYNC_CLOCK_WAKE};
    CHECK_EQ_U64(test, outside_system.outlet_count, OUTSIDE_OUTLET_COUNT);
    for (uint16_t index = 0; index < outside_system.outlet_count && index < OUTSIDE_OUTLET_COUNT; index++) {
        CHECK_EQ_U64(test, outside_system.outlets[index].kind, kinds[index]);
        CHECK(test, outside_system.outlets[index].entry == (index < 3 ? &outcall_request_entry : &clock_wake_entry));
    }
}

static void t_the_budgets_are_measured_not_4_8s(ctest_t *test) {
    CHECK(test, outside_system.foreign == &outside_foreign);
    CHECK_EQ_U64(test, outside_system.step_bytes, 1048576);
    CHECK_EQ_U64(test, outside_system.inbox_bytes, 196608);
    CHECK_EQ_U64(test, outside_system.inbox_inputs, 4);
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
    for (uint16_t index = 0; index < outside_system.subsystem_count; index++) {
        largest = largest_scratch(&outside_system.subsystems[index], largest);
    }
    CHECK_EQ_U64(test, largest, OUTSIDE_SCRATCH_BYTES);
    CHECK_EQ_U64(test, sync_ask_module.scratch_bytes, 262400);
    CHECK(test, d1_request_module.scratch_bytes <= OUTSIDE_SCRATCH_BYTES);
    CHECK(test, viva_parse_module.scratch_bytes <= OUTSIDE_SCRATCH_BYTES);
}

CTEST_SUITE("outside_instances",
            {"the_system_has_four_subsystems_in_slot_order", t_the_system_has_four_subsystems_in_slot_order},
            {"the_slots_are_the_positions_of_the_subsystems", t_the_slots_are_the_positions_of_the_subsystems},
            {"the_icash_instances_are_in_order", t_the_icash_instances_are_in_order},
            {"the_d1_instances_are_in_order", t_the_d1_instances_are_in_order},
            {"the_viva_instances_are_in_order", t_the_viva_instances_are_in_order},
            {"the_sync_instances_are_in_order", t_the_sync_instances_are_in_order},
            {"the_shared_instances_are_venue_money_status", t_the_shared_instances_are_venue_money_status},
            {"the_state_sizes_are_those_of_the_modules", t_the_state_sizes_are_those_of_the_modules},
            {"the_inputs_are_ticks_answers_blob_notices_and_settings", t_the_inputs_are_ticks_answers_blob_notices_and_settings},
            {"the_last_inputs_are_the_venue_settings", t_the_last_inputs_are_the_venue_settings},
            {"the_outlets_are_the_three_requests_and_the_four_wakes",
             t_the_outlets_are_the_three_requests_and_the_four_wakes},
            {"the_budgets_are_measured_not_4_8s", t_the_budgets_are_measured_not_4_8s},
            {"the_scratch_is_the_largest_need_of_any_module", t_the_scratch_is_the_largest_need_of_any_module})
