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
    evreach_expect_found(test, &kit->application, &expect);
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH, &CLEAN);
}

static void passes(ctest_t *test, kit_app *kit) {
    evreach_expect_passes(test, &kit->application);
}

static void drop_route(kit_app *kit, uint16_t route) {
    kit->routes[route] = kit->routes[kit->application.route_count - 1u];
    kit->application.route_count = (uint16_t)(kit->application.route_count - 1u);
}

static void t_emit_of_a_foreign_kind_without_route_from_the_system(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    drop_route(kit, 0);
    found_strict_only(test, kit, (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 0});
    passes(test, evreach_kit_demo());
}

static void t_handler_of_a_foreign_kind_without_route_into_the_system(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    drop_route(kit, 1);
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADDED, 1});
    passes(test, evreach_kit_demo());
}

static void t_fold_of_a_foreign_kind_without_route_into_the_system(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    evreach_kit_module_named(kit, "desk.desk")->module.handler_count = 2;
    kit->copies[DEMO_KIOSK].shared[0] = kiosk_copy_instance;
    evreach_kit_system(kit, DEMO_KIOSK)->shared_count = 1;
    passes(test, kit);
    drop_route(kit, 2);
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, NONE, 0, FOREIGN_COUNTS_REFUSED, 0});
}

static kit_module *desk_folding_its_forward(kit_app *kit) {
    kit_module *desk = evreach_kit_module_named(kit, "desk.desk");
    desk->folds[0][3] = (ev_fold){.kind = SLOT_FIRST, .least = sizeof(counts_add), .entry = &evreach_counts_add_entry,
                                  .fold = evreach_fix_fold};
    desk->selectors[0].fold_count = 4;
    return desk;
}

static void t_a_fold_of_an_own_routed_out_foreign_kind_passes(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    desk_folding_its_forward(kit);
    passes(test, kit);
}

static void t_a_handler_of_an_own_routed_out_foreign_kind_is_still_finding_21(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit_module *desk = desk_folding_its_forward(kit);
    desk->handlers[3] = (ev_handler){.kind = SLOT_FIRST, .least = sizeof(counts_add), .entry = &evreach_counts_add_entry,
                                     .handle = evreach_fix_handle, .emits = desk->emits[3], .emit_count = 0};
    desk->module.handler_count = 4;
    found_strict_only(test, kit, (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 3});
    desk->module.handler_count = 3;
    passes(test, kit);
}

static void t_a_fold_of_a_foreign_kind_routed_neither_way_is_finding_21(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit_module *desk = desk_folding_its_forward(kit);
    desk->handlers[0].emit_count = 2;
    drop_route(kit, 0);
    found_strict_only(test, kit, (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 6});
}

static void t_a_fold_routed_only_out_of_another_system_is_finding_21(ctest_t *test) {
    kit_app *kit = kit_fleet();
    kit_module *desk = desk_folding_its_forward(kit);
    desk->handlers[0].emit_count = 2;
    evreach_kit_system(kit, FLEET_DEPOT)->foreign = &evreach_kiosk_foreign_catalog;
    kit->routes[0] = (ev_route){FLEET_DEPOT, FOREIGN_COUNTS_ADD, DEMO_TALLY, COUNTS_ADD, &evreach_counts_add_entry, false};
    found_strict_only(test, kit, (expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 6});
}

static void t_a_fold_of_an_unlisted_foreign_kind_is_still_kind_unknown(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit_module *counter = evreach_kit_module_named(kit, "counts.counter");
    evwire_args args = {.application = &kit->application, .mode = EVWIRE_STRICT};
    evwire_report report;
    counter->folds[0][1] = (ev_fold){.kind = FOREIGN_COUNTS_ADD, .least = sizeof(counts_add),
                                     .entry = &evreach_counts_add_entry, .fold = evreach_fix_fold};
    counter->selectors[0].fold_count = 2;
    CHECK_EQ_I64(test, evreach_check(&args, &report), EVWIRE_UNKNOWN_KIND);
    CHECK_EQ_U64(test, report.system, DEMO_TALLY);
    CHECK_EQ_U64(test, report.kind, FOREIGN_COUNTS_ADD);
    CHECK_EQ_U64(test, report.other, 2);
    desk_folding_its_forward(kit)->folds[0][3].kind = FOREIGN_COUNTS_REFUSED + 1;
    counter->selectors[0].fold_count = 1;
    CHECK_EQ_I64(test, evreach_check(&args, &report), EVWIRE_UNKNOWN_KIND);
    CHECK_EQ_U64(test, report.system, DEMO_KIOSK);
    CHECK_EQ_U64(test, report.kind, FOREIGN_COUNTS_REFUSED + 1);
    CHECK_EQ_U64(test, report.other, 6);
}

static void t_emitted_kind_without_subscriber(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit_module *desk = evreach_kit_module_named(kit, "desk.desk");
    desk->selectors[1].fold_count = 0;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, 0, 1, DESK_ROLL_PRESENT, 0});
    desk->selectors[1].fold_count = 1;
    passes(test, kit);
}

static void t_outlet_is_a_subscriber(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit_module *desk = evreach_kit_module_named(kit, "desk.desk");
    desk->selectors[0].fold_count = 2;
    passes(test, kit);
    evreach_kit_system(kit, DEMO_KIOSK)->outlet_count = 0;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, 0, 0, DESK_ANSWER, 0});
}

static void t_route_from_the_system_is_a_subscriber(ctest_t *test) {
    kit_app *kit = kit_fleet();
    const evwire_place roster = {.system = FLEET_DEPOT, .subsystem = 0, .instance = 0};
    const evwire_place roll = {.system = FLEET_DEPOT, .subsystem = 0, .instance = 1};
    *evreach_kit_instance(kit, &roster) = *evreach_kit_instance(kit, &roll);
    evreach_kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 1;
    drop_route(kit, FLEET_INTO_DEPOT);
    passes(test, kit);
    kit->application.route_count = FLEET_INTO_DEPOT;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, FLEET_DEPOT, 0, 0, STOCK_ROLL_PRESENT, 0});
}

static void t_input_without_subscriber_and_recorded_only_twin(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit->copies[LEDGER_MONEY].inputs[2] = (ev_kind_ref){.kind = BANK_SLIP, .entry = &bank_slip_entry};
    evreach_kit_system(kit, LEDGER_MONEY)->input_count = 3;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, NONE, NONE, BANK_SLIP, 2});
    kit->copies[LEDGER_MONEY].inputs[2] = (ev_kind_ref){.kind = BANK_STUB, .entry = &bank_stub_entry};
    passes(test, kit);
}

static void t_emit_without_subscriber_and_recorded_only_twin(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *teller = evreach_kit_module_named(kit, "bank.teller");
    teller->emits[0][0] = (ev_emit){.kind = BANK_SLIP, .most = 1, .entry = &bank_slip_entry};
    teller->handlers[0].emit_count = 1;
    found_strict_only(test, kit, (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, BANK, 0, BANK_SLIP, 0});
    teller->emits[0][0] = (ev_emit){.kind = BANK_STUB, .most = 1, .entry = &bank_stub_entry};
    passes(test, kit);
}

static void t_route_into_a_kind_nobody_consumes(ctest_t *test) {
    kit_app *kit = kit_fleet();
    kit->application.route_count = FLEET_FROM_DEPOT;
    evreach_kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 0;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, FLEET_DEPOT, NONE, NONE, STOCK_ROLL_PRESENT, 4});
    evreach_kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 1;
    passes(test, kit);
}

static void t_route_into_a_kind_nobody_consumes_in_the_worked_application(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    evreach_kit_module_named(kit, "desk.desk")->module.handler_count = 2;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_REFUSED, 2});
    evreach_kit_module_named(kit, "desk.desk")->module.handler_count = 3;
    passes(test, kit);
}

static void fold_roll_present_by_slot(kit_module *teller) {
    teller->slots[0] = &evreach_roll_present_entry;
    teller->module.slots = teller->slots;
    teller->module.slot_count = 1;
    teller->folds[0][1] = (ev_fold){.kind = FIX_SLOT, .least = sizeof(roll_present), .entry = &evreach_roll_present_entry,
                                    .fold = evreach_fix_fold};
    teller->selectors[0].fold_count = 2;
}

static void t_further_binds_of_a_fold_slot_subscribe(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *sales = evreach_kit_module_named(kit, "money.sales");
    evwire_place place = {.system = LEDGER_MONEY, .subsystem = BANK, .instance = 0};
    sales->emits[0][1] = (ev_emit){.kind = MONEY_ROLL_PRESENT, .most = 1, .entry = &evreach_roll_present_entry};
    sales->handlers[0].emit_count = 2;
    fold_roll_present_by_slot(evreach_kit_module_named(kit, "bank.teller"));
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, 0, 0, MONEY_ROLL_PRESENT, 0});
    evreach_kit_binds(kit, &place)[0] = (ev_bind){.slot = 0, .kind = BANK_ROLL_PRESENT};
    evreach_kit_binds(kit, &place)[1] = (ev_bind){.slot = 0, .kind = MONEY_ROLL_PRESENT};
    evreach_kit_instance(kit, &place)->bind_count = 1;
    found_strict_only(test, kit,
                      (expect_report){EVWIRE_NO_SUBSCRIBER, LEDGER_MONEY, 0, 0, MONEY_ROLL_PRESENT, 0});
    evreach_kit_instance(kit, &place)->bind_count = 2;
    passes(test, kit);
    evreach_kit_binds(kit, &place)[0] = (ev_bind){.slot = 0, .kind = MONEY_ROLL_PRESENT};
    evreach_kit_instance(kit, &place)->bind_count = 1;
    passes(test, kit);
}

static void t_finding_21_reported_before_finding_22(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    drop_route(kit, 1);
    evreach_kit_module_named(kit, "desk.desk")->selectors[1].fold_count = 0;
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
            {"a_fold_of_an_own_routed_out_foreign_kind_passes", t_a_fold_of_an_own_routed_out_foreign_kind_passes},
            {"a_handler_of_an_own_routed_out_foreign_kind_is_still_finding_21",
             t_a_handler_of_an_own_routed_out_foreign_kind_is_still_finding_21},
            {"a_fold_of_a_foreign_kind_routed_neither_way_is_finding_21",
             t_a_fold_of_a_foreign_kind_routed_neither_way_is_finding_21},
            {"a_fold_routed_only_out_of_another_system_is_finding_21",
             t_a_fold_routed_only_out_of_another_system_is_finding_21},
            {"a_fold_of_an_unlisted_foreign_kind_is_still_kind_unknown",
             t_a_fold_of_an_unlisted_foreign_kind_is_still_kind_unknown},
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
