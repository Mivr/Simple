#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { NONE = EVWIRE_NONE };

static const evwire_place DESK = {.system = DEMO_KIOSK, .subsystem = 0, .instance = 0};

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    expect_found(test, &kit->application, &expect);
}

static void passes(ctest_t *test, kit_app *kit) {
    expect_passes(test, &kit->application);
}

static void t_arg_for_application_lists(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->application.name = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, NONE, NONE, NONE, NONE, NONE});
    kit->application.name = "demo";
    kit->application.routes = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, NONE, NONE, NONE, NONE, NONE});
    kit->application.routes = kit->routes;
    kit->application.systems = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, NONE, NONE, NONE, NONE, NONE});
    kit->application.systems = kit->systems;
    kit->systems[DEMO_TALLY] = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_TALLY, NONE, NONE, NONE, NONE});
    kit->systems[DEMO_TALLY] = kit_system(kit, DEMO_TALLY);
    passes(test, kit);
}

static void t_arg_for_system_lists(ctest_t *test) {
    kit_app *kit = kit_demo();
    ev_system *kiosk = kit_system(kit, DEMO_KIOSK);
    const expect_report bad = {EVWIRE_ARG, DEMO_KIOSK, NONE, NONE, NONE, NONE};
    kiosk->name = NULL;
    found(test, kit, bad);
    kiosk->name = "kiosk";
    kiosk->subsystems = NULL;
    found(test, kit, bad);
    kiosk->subsystems = kit->copies[DEMO_KIOSK].subsystems;
    kiosk->shared_count = 1;
    kiosk->shared = NULL;
    found(test, kit, bad);
    kiosk->shared_count = 0;
    kiosk->inputs = NULL;
    found(test, kit, bad);
    kiosk->inputs = kit->copies[DEMO_KIOSK].inputs;
    kiosk->outlets = NULL;
    found(test, kit, bad);
    kiosk->outlets = kit->copies[DEMO_KIOSK].outlets;
    passes(test, kit);
}

static void t_arg_for_input_or_outlet_without_entry(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->copies[DEMO_KIOSK].inputs[0].entry = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, NONE, NONE, DESK_ASK, 0});
    kit->copies[DEMO_KIOSK].inputs[0].entry = &evwire_desk_ask_entry;
    kit->copies[DEMO_KIOSK].outlets[0].entry = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, NONE, NONE, DESK_ANSWER, 0});
    kit->copies[DEMO_KIOSK].outlets[0].entry = &evwire_desk_answer_entry;
    passes(test, kit);
}

static void t_arg_for_subsystem_without_name_catalog_or_instances(ctest_t *test) {
    kit_app *kit = kit_demo();
    ev_subsystem *counts = kit_subsystem(kit, DEMO_TALLY, 0);
    const expect_report bad = {EVWIRE_ARG, DEMO_TALLY, 0, NONE, NONE, NONE};
    counts->name = NULL;
    found(test, kit, bad);
    counts->name = "counts";
    counts->catalog = NULL;
    found(test, kit, bad);
    counts->catalog = &evwire_counts_catalog;
    counts->instances = NULL;
    found(test, kit, bad);
    counts->instances = kit->copies[DEMO_TALLY].instances[0];
    passes(test, kit);
}

static void t_arg_for_instance_without_module_state_or_binds(ctest_t *test) {
    kit_app *kit = kit_demo();
    ev_instance *desk = kit_instance(kit, &DESK);
    void *state = desk->state;
    const expect_report bad = {EVWIRE_ARG, DEMO_KIOSK, 0, 0, NONE, NONE};
    desk->module = NULL;
    found(test, kit, bad);
    desk->module = &kit_module_named(kit, "desk.desk")->module;
    desk->state = NULL;
    found(test, kit, bad);
    desk->state = state;
    desk->bind_count = 1;
    desk->binds = NULL;
    found(test, kit, bad);
    desk->bind_count = 0;
    passes(test, kit);
}

static void t_arg_for_module_lists(ctest_t *test) {
    kit_app *kit = kit_demo();
    ev_module *desk = &kit_module_named(kit, "desk.desk")->module;
    const ev_module saved = *desk;
    const expect_report bad = {EVWIRE_ARG, DEMO_KIOSK, 0, 0, NONE, NONE};
    desk->name = NULL;
    found(test, kit, bad);
    *desk = saved;
    desk->handlers = NULL;
    found(test, kit, bad);
    *desk = saved;
    desk->reads = NULL;
    found(test, kit, bad);
    *desk = saved;
    desk->selectors = NULL;
    found(test, kit, bad);
    *desk = saved;
    desk->slots = NULL;
    found(test, kit, bad);
    *desk = saved;
    passes(test, kit);
}

static void t_arg_for_selector_and_read_without_names_or_folds(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->selectors[1].name = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->selectors[1].name = "desk.roster";
    desk->selectors[0].folds = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, NONE, 0});
    desk->selectors[0].folds = desk->folds[0];
    desk->reads[1].selector = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->reads[1].selector = "desk.roster";
    passes(test, kit);
}

static void t_arg_for_handler_row_without_thunk_entry_or_emits(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    const expect_report bad = {EVWIRE_ARG, DEMO_KIOSK, 0, 0, SLOT_SECOND, 1};
    desk->handlers[1].handle = NULL;
    found(test, kit, bad);
    desk->handlers[1].handle = fix_handle;
    desk->handlers[1].entry = NULL;
    found(test, kit, bad);
    desk->handlers[1].entry = &evwire_counts_added_entry;
    desk->handlers[1].emits = NULL;
    found(test, kit, bad);
    desk->handlers[1].emits = desk->emits[1];
    passes(test, kit);
}

static void t_arg_for_emit_without_entry_on_absolute_kind(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->emits[0][1].entry = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, DESK_WAITING, 0});
    desk->emits[0][1].entry = &evwire_desk_waiting_entry;
    passes(test, kit);
}

static void group_rows(kit_module *desk, uint16_t handler, uint16_t emit, uint16_t group, uint16_t group_most) {
    desk->emits[handler][emit].group = group;
    desk->emits[handler][emit].group_most = group_most;
}

static void t_arg_for_a_group_in_two_handler_rows(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    group_rows(desk, 0, 0, 1, 2);
    group_rows(desk, 0, 1, 1, 2);
    passes(test, kit);
    group_rows(desk, 1, 0, 1, 2);
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, DESK_ANSWER, 0});
    group_rows(desk, 1, 0, 2, 1);
    passes(test, kit);
}

static void t_arg_for_a_group_whose_rows_disagree_on_its_most(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    group_rows(desk, 0, 0, 1, 2);
    group_rows(desk, 0, 1, 1, 3);
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, DESK_WAITING, 0});
    group_rows(desk, 0, 1, 1, 2);
    passes(test, kit);
}

static void t_arg_for_a_group_most_without_a_group(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    group_rows(desk, 0, 1, 0, 2);
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_KIOSK, 0, 0, DESK_WAITING, 0});
    group_rows(desk, 0, 1, 0, 0);
    passes(test, kit);
}

static void t_arg_for_fold_row_without_thunk_or_entry(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    const expect_report bad = {EVWIRE_ARG, DEMO_KIOSK, 0, 0, DESK_WAITING, 4};
    desk->folds[0][1].fold = NULL;
    found(test, kit, bad);
    desk->folds[0][1].fold = fix_fold;
    desk->folds[0][1].entry = NULL;
    found(test, kit, bad);
    desk->folds[0][1].entry = &evwire_desk_waiting_entry;
    passes(test, kit);
}

static void t_arg_for_route_without_entry(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->routes[2].entry = NULL;
    found(test, kit, (expect_report){EVWIRE_ARG, DEMO_TALLY, NONE, NONE, COUNTS_REFUSED, 2});
    kit->routes[2].entry = &evwire_counts_refused_entry;
    passes(test, kit);
}

CTEST_SUITE("evwire_arg",
            {"arg_for_application_lists", t_arg_for_application_lists},
            {"arg_for_system_lists", t_arg_for_system_lists},
            {"arg_for_input_or_outlet_without_entry", t_arg_for_input_or_outlet_without_entry},
            {"arg_for_subsystem_without_name_catalog_or_instances", t_arg_for_subsystem_without_name_catalog_or_instances},
            {"arg_for_instance_without_module_state_or_binds", t_arg_for_instance_without_module_state_or_binds},
            {"arg_for_module_lists", t_arg_for_module_lists},
            {"arg_for_selector_and_read_without_names_or_folds", t_arg_for_selector_and_read_without_names_or_folds},
            {"arg_for_handler_row_without_thunk_entry_or_emits", t_arg_for_handler_row_without_thunk_entry_or_emits},
            {"arg_for_emit_without_entry_on_absolute_kind", t_arg_for_emit_without_entry_on_absolute_kind},
            {"arg_for_a_group_in_two_handler_rows", t_arg_for_a_group_in_two_handler_rows},
            {"arg_for_a_group_whose_rows_disagree_on_its_most", t_arg_for_a_group_whose_rows_disagree_on_its_most},
            {"arg_for_a_group_most_without_a_group", t_arg_for_a_group_most_without_a_group},
            {"arg_for_fold_row_without_thunk_or_entry", t_arg_for_fold_row_without_thunk_or_entry},
            {"arg_for_route_without_entry", t_arg_for_route_without_entry})
