#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/expect.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"

static void expect_link_rule(ctest_t *test, const ev_application *application, evplan_rc result,
                             const expect_report *expect) {
    evplan_expect_wiring_passes(test, application, EVWIRE_STRICT);
    expect_refused(test, application, result, expect);
    expect_result(test, application, EVWIRE_BENCH, EVPLAN_OK);
}

static void t_demo_passes_every_link_rule(ctest_t *test) {
    expect_result(test, &evplan_demo_application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &evplan_fleet_application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_routed_kind_read_only_by_a_route_out_is_unread(ctest_t *test) {
    kit_app *kit = evplan_kit_fleet();
    const expect_report expect = {EVWIRE_OK, FLEET_DEPOT, EVWIRE_NONE, EVWIRE_NONE, STOCK_ROLL_PRESENT,
                                  FLEET_INTO_DEPOT, 0, 0};
    evplan_kit_module_named(kit, "stock.roster")->selectors[0].fold_count = 0;
    expect_link_rule(test, &kit->application, EVPLAN_ROUTED_UNREAD, &expect);
}

static void t_routed_kind_with_a_fold_is_read(ctest_t *test) {
    kit_app *kit = evplan_kit_fleet();
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK(test, evplan_kind_of(box_plan(), FLEET_DEPOT, STOCK_ROLL_PRESENT)->fold_count == 1);
}

static void t_route_whose_source_only_folds_is_unfed(ctest_t *test) {
    kit_app *kit = evplan_kit_fleet();
    const expect_report expect = {EVWIRE_OK, FLEET_DEPOT, EVWIRE_NONE, EVWIRE_NONE, STOCK_ROLL_PRESENT,
                                  FLEET_FROM_DEPOT, 0, 0};
    evplan_kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 1;
    expect_link_rule(test, &kit->application, EVPLAN_ROUTE_UNFED, &expect);
}

static void t_route_whose_source_emits_nothing_is_unfed(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_KIOSK, EVWIRE_NONE, EVWIRE_NONE, FOREIGN_COUNTS_ADD, 0, 0, 0};
    evplan_kit_module_named(kit, "desk.desk")->handlers[0].emit_count = 2;
    expect_link_rule(test, &kit->application, EVPLAN_ROUTE_UNFED, &expect);
}

static void t_route_whose_source_emits_is_fed(ctest_t *test) {
    expect_result(test, &evplan_fleet_application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK(test, (evplan_kind_of(box_plan(), FLEET_DEPOT, STOCK_ROLL_PRESENT)->flags & EVPLAN_EMITTED) != 0);
}

static kit_app *noted_demo(void) {
    kit_app *kit = evplan_kit_demo();
    ev_system *kiosk = evplan_kit_system(kit, DEMO_KIOSK);
    evplan_kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &counts_noted_catalog;
    kiosk->foreign = &kiosk_foreign_noted_catalog;
    kit->copies[DEMO_KIOSK].inputs[1] = (ev_kind_ref){FOREIGN_COUNTS_NOTED, &counts_noted_entry};
    kiosk->input_count = 2;
    return kit;
}

static void t_recorded_only_foreign_input_without_route(ctest_t *test) {
    kit_app *kit = noted_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_KIOSK, EVWIRE_NONE, EVWIRE_NONE, FOREIGN_COUNTS_NOTED, 1, 0, 0};
    expect_link_rule(test, &kit->application, EVPLAN_FOREIGN_INPUT, &expect);
}

static void t_recorded_only_foreign_input_routed_out(ctest_t *test) {
    kit_app *kit = noted_demo();
    kit->routes[4] = (ev_route){DEMO_KIOSK, FOREIGN_COUNTS_NOTED, DEMO_TALLY, COUNTS_NOTED, &counts_noted_entry, false};
    kit->application.route_count = 5;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), DEMO_KIOSK, FOREIGN_COUNTS_NOTED)->target_count, 1);
}

static void t_handled_foreign_input_without_route(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_KIOSK, EVWIRE_NONE, EVWIRE_NONE, FOREIGN_COUNTS_ADDED, 1, 0, 0};
    kit->copies[DEMO_KIOSK].inputs[1] = (ev_kind_ref){FOREIGN_COUNTS_ADDED, &evplan_counts_added_entry};
    evplan_kit_system(kit, DEMO_KIOSK)->input_count = 2;
    expect_link_rule(test, &kit->application, EVPLAN_FOREIGN_INPUT, &expect);
    kit->routes[4] = (ev_route){DEMO_KIOSK, FOREIGN_COUNTS_ADDED, DEMO_TALLY, COUNTS_ADDED, &evplan_counts_added_entry, false};
    kit->application.route_count = 5;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_link_rules_run_in_their_order(ctest_t *test) {
    kit_app *kit = evplan_kit_fleet();
    evplan_kit_module_named(kit, "stock.roster")->selectors[0].fold_count = 0;
    evplan_kit_subsystem(kit, FLEET_DEPOT, 0)->instance_count = 1;
    evplan_expect_wiring_passes(test, &kit->application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_ROUTED_UNREAD);
    kit = noted_demo();
    evplan_kit_module_named(kit, "desk.desk")->handlers[0].emit_count = 2;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_ROUTE_UNFED);
}

CTEST_SUITE("evplan_links",
            {"demo_passes_every_link_rule", t_demo_passes_every_link_rule},
            {"routed_kind_read_only_by_a_route_out_is_unread", t_routed_kind_read_only_by_a_route_out_is_unread},
            {"routed_kind_with_a_fold_is_read", t_routed_kind_with_a_fold_is_read},
            {"route_whose_source_only_folds_is_unfed", t_route_whose_source_only_folds_is_unfed},
            {"route_whose_source_emits_nothing_is_unfed", t_route_whose_source_emits_nothing_is_unfed},
            {"route_whose_source_emits_is_fed", t_route_whose_source_emits_is_fed},
            {"recorded_only_foreign_input_without_route", t_recorded_only_foreign_input_without_route},
            {"recorded_only_foreign_input_routed_out", t_recorded_only_foreign_input_routed_out},
            {"handled_foreign_input_without_route", t_handled_foreign_input_without_route},
            {"link_rules_run_in_their_order", t_link_rules_run_in_their_order})
