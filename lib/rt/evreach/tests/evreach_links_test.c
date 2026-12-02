#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evreach/tests/expect.h"
#include "lib/rt/evreach/tests/fixtures/fixtures.h"
#include "lib/rt/evreach/tests/kit.h"

enum { NONE = EVWIRE_NONE, BANK = LEDGER_BANK_SUBSYSTEM };

static const expect_report CLEAN = {EVWIRE_OK, NONE, NONE, NONE, NONE, NONE};

static void found_strict_only(ctest_t *test, kit_app *kit, expect_report expect) {
    expect_found(test, &kit->application, &expect);
    expect_mode(test, &kit->application, EVWIRE_BENCH, &CLEAN);
}

static void passes(ctest_t *test, kit_app *kit) {
    expect_passes(test, &kit->application);
}

static void drop_route(kit_app *kit, uint16_t route) {
    kit->routes[route] = kit->routes[kit->application.route_count - 1u];
    kit->application.route_count = (uint16_t)(kit->application.route_count - 1u);
}

static void t_emit_of_a_foreign_kind_without_route_from_the_system(ctest_t *test) {
    kit_app *kit = kit_demo();
    drop_route(kit, 0);
    found_strict_only(test, kit, (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 0});
    passes(test, kit_demo());
}

static void t_handler_of_a_foreign_kind_without_route_into_the_system(ctest_t *test) {
    kit_app *kit = kit_demo();
    drop_route(kit, 1);
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADDED, 1});
    passes(test, kit_demo());
}

static void t_fold_of_a_foreign_kind_without_route_into_the_system(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module_named(kit, "desk.desk")->module.handler_count = 2;
    kit->copies[DEMO_KIOSK].shared[0] = kiosk_copy_instance;
    kit_system(kit, DEMO_KIOSK)->shared_count = 1;
    passes(test, kit);
    drop_route(kit, 2);
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, NONE, 0, FOREIGN_COUNTS_REFUSED, 0});
}

static void t_emitted_kind_without_subscriber(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->selectors[1].fold_count = 0;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, 0, 1, DESK_ROLL_PRESENT, 0});
    desk->selectors[1].fold_count = 1;
    passes(test, kit);
}

static void t_outlet_is_a_subscriber(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->selectors[0].fold_count = 2;
    passes(test, kit);
    kit_system(kit, DEMO_KIOSK)->outlet_count = 0;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, 0, 0, DESK_ANSWER, 0});
}

static void t_route_from_the_system_is_a_subscriber(ctest_t *test) {
    kit_app *kit = kit_fleet();
    const evwire_place roster = {.system = FLEET_DEPOT, .subsystem = 0, .instance = 0};
    const evwire_place roll = {.system = FLEET_DEPOT, .subsystem = 0, .instance = 1};
    *kit_instance(kit, &roster) = *kit_instance(kit, &roll);
    kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 1;
    drop_route(kit, FLEET_INTO_DEPOT);
    passes(test, kit);
    kit->application.route_count = FLEET_INTO_DEPOT;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, FLEET_DEPOT, 0, 0, STOCK_ROLL_PRESENT, 0});
}

static void t_input_without_subscriber_and_recorded_only_twin(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit->copies[LEDGER_MONEY].inputs[2] = (ev_kind_ref){.kind = BANK_SLIP, .entry = &bank_slip_entry};
    kit_system(kit, LEDGER_MONEY)->input_count = 3;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, NONE, NONE, BANK_SLIP, 2});
    kit->copies[LEDGER_MONEY].inputs[2] = (ev_kind_ref){.kind = BANK_STUB, .entry = &bank_stub_entry};
    passes(test, kit);
}

static void t_emit_without_subscriber_and_recorded_only_twin(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *teller = kit_module_named(kit, "bank.teller");
    teller->emits[0][0] = (ev_emit){.kind = BANK_SLIP, .most = 1, .entry = &bank_slip_entry};
    teller->handlers[0].emit_count = 1;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, BANK, 0, BANK_SLIP, 0});
    teller->emits[0][0] = (ev_emit){.kind = BANK_STUB, .most = 1, .entry = &bank_stub_entry};
    passes(test, kit);
}

static void t_route_into_a_kind_nobody_consumes(ctest_t *test) {
    kit_app *kit = kit_fleet();
    kit->application.route_count = FLEET_FROM_DEPOT;
    kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 0;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, FLEET_DEPOT, NONE, NONE, STOCK_ROLL_PRESENT, 4});
    kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 1;
    passes(test, kit);
}

static void t_route_into_a_kind_nobody_consumes_in_the_worked_application(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module_named(kit, "desk.desk")->module.handler_count = 2;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_REFUSED, 2});
    kit_module_named(kit, "desk.desk")->module.handler_count = 3;
    passes(test, kit);
}

static void fold_roll_present_by_slot(kit_module *teller) {
    teller->slots[0] = &roll_present_entry;
    teller->module.slots = teller->slots;
    teller->module.slot_count = 1;
    teller->folds[0][1] = (ev_fold){.kind = FIX_SLOT, .least = sizeof(roll_present), .entry = &roll_present_entry,
                                    .fold = fix_fold};
    teller->selectors[0].fold_count = 2;
}

static void t_further_binds_of_a_fold_slot_subscribe(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *sales = kit_module_named(kit, "money.sales");
    evwire_place place = {.system = LEDGER_MONEY, .subsystem = BANK, .instance = 0};
    sales->emits[0][1] = (ev_emit){.kind = MONEY_ROLL_PRESENT, .most = 1, .entry = &roll_present_entry};
    sales->handlers[0].emit_count = 2;
    fold_roll_present_by_slot(kit_module_named(kit, "bank.teller"));
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, 0, 0, MONEY_ROLL_PRESENT, 0});
    kit_binds(kit, &place)[0] = (ev_bind){.slot = 0, .kind = BANK_ROLL_PRESENT};
    kit_binds(kit, &place)[1] = (ev_bind){.slot = 0, .kind = MONEY_ROLL_PRESENT};
    kit_instance(kit, &place)->bind_count = 1;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, 0, 0, MONEY_ROLL_PRESENT, 0});
    kit_instance(kit, &place)->bind_count = 2;
    passes(test, kit);
    kit_binds(kit, &place)[0] = (ev_bind){.slot = 0, .kind = MONEY_ROLL_PRESENT};
    kit_instance(kit, &place)->bind_count = 1;
    passes(test, kit);
}

static void t_finding_21_reported_before_finding_22(ctest_t *test) {
    kit_app *kit = kit_demo();
    drop_route(kit, 1);
    kit_module_named(kit, "desk.desk")->selectors[1].fold_count = 0;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADDED, 1});
}

CTEST_SUITE("evreach_links",
            {"emit_of_a_foreign_kind_without_route_from_the_system",
             t_emit_of_a_foreign_kind_without_route_from_the_system},
            {"handler_of_a_foreign_kind_without_route_into_the_system",
             t_handler_of_a_foreign_kind_without_route_into_the_system},
            {"fold_of_a_foreign_kind_without_route_into_the_system",
             t_fold_of_a_foreign_kind_without_route_into_the_system},
            {"emitted_kind_without_subscriber", t_emitted_kind_without_subscriber},
            {"outlet_is_a_subscriber", t_outlet_is_a_subscriber},
            {"route_from_the_system_is_a_subscriber", t_route_from_the_system_is_a_subscriber},
            {"input_without_subscriber_and_recorded_only_twin", t_input_without_subscriber_and_recorded_only_twin},
            {"emit_without_subscriber_and_recorded_only_twin", t_emit_without_subscriber_and_recorded_only_twin},
            {"route_into_a_kind_nobody_consumes", t_route_into_a_kind_nobody_consumes},
            {"route_into_a_kind_nobody_consumes_in_the_worked_application",
             t_route_into_a_kind_nobody_consumes_in_the_worked_application},
            {"further_binds_of_a_fold_slot_subscribe", t_further_binds_of_a_fold_slot_subscribe},
            {"finding_21_reported_before_finding_22", t_finding_21_reported_before_finding_22})
