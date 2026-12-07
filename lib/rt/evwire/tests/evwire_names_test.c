#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { NONE = EVWIRE_NONE };

static const evwire_place TALLY_COUNTER = {.system = DEMO_TALLY, .subsystem = 0, .instance = 0};
static const evwire_place TALLY_ROLL = {.system = DEMO_TALLY, .subsystem = 0, .instance = 1};
static const evwire_place MONEY_SHARED = {.system = 0, .subsystem = NONE, .instance = 0};
static const evwire_place BANK_ROLL = {.system = 0, .subsystem = 1, .instance = 0};
static ev_catalog renamed_catalog;
static ev_module module_copy;
static _Alignas(8) unsigned char spare_state[COUNTER_STATE_BYTES];

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    expect_found(test, &kit->application, &expect);
}

static void t_system_and_subsystem_names_break_grammar(ctest_t *test) {
    static const char *const bad[] = {"Kiosk", "kiosk.desk", "9kiosk", "", "a_system_name_that_runs_past_forty_seven_bytes_x"};
    kit_app *kit = kit_demo();
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        kit_system(kit, DEMO_KIOSK)->name = bad[index];
        found(test, kit, (expect_report){EVWIRE_NAME, DEMO_KIOSK, NONE, NONE, NONE, NONE});
    }
    kit_system(kit, DEMO_KIOSK)->name = "kiosk";
    kit_subsystem(kit, DEMO_KIOSK, 0)->name = "Desk";
    found(test, kit, (expect_report){EVWIRE_NAME, DEMO_KIOSK, 0, NONE, NONE, NONE});
    kit_subsystem(kit, DEMO_KIOSK, 0)->name = "desk";
    expect_passes(test, &kit->application);
}

static void t_subsystem_named_unlike_its_catalog(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_subsystem(kit, DEMO_TALLY, 0)->name = "counter";
    found(test, kit, (expect_report){EVWIRE_NAME, DEMO_TALLY, 0, NONE, NONE, NONE});
    kit_subsystem(kit, DEMO_TALLY, 0)->name = "counts";
    expect_passes(test, &kit->application);
}

static void t_subsystem_named_like_a_listed_library(ctest_t *test) {
    kit_app *kit = kit_money();
    renamed_catalog = evwire_bank_catalog;
    renamed_catalog.name = "money.roll";
    kit_subsystem(kit, 0, 1)->name = "roll";
    kit_subsystem(kit, 0, 1)->catalog = &renamed_catalog;
    found(test, kit, (expect_report){EVWIRE_NAME, 0, 1, NONE, NONE, 0});
    kit_subsystem(kit, 0, 1)->name = "bank";
    kit_subsystem(kit, 0, 1)->catalog = &evwire_bank_catalog;
    expect_passes(test, &kit->application);
}

static void t_module_names_and_their_prefix(ctest_t *test) {
    static const char *const bad[] = {"counter", "desk.counter", "tally.counter", "counts.", "counts.Counter"};
    kit_app *kit = kit_demo();
    kit_module *counter = kit_module_named(kit, "counts.counter");
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        counter->module.name = bad[index];
        found(test, kit, (expect_report){EVWIRE_NAME, DEMO_TALLY, 0, 0, NONE, NONE});
    }
    counter->module.name = "counts.counter";
    expect_passes(test, &kit->application);
}

static void t_generic_module_needs_its_library_listed(ctest_t *test) {
    kit_app *kit = kit_demo();
    renamed_catalog = evwire_counts_catalog;
    renamed_catalog.library_count = 0;
    kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &renamed_catalog;
    found(test, kit, (expect_report){EVWIRE_NAME, DEMO_TALLY, 0, 1, NONE, NONE});
    kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &evwire_counts_catalog;
    expect_passes(test, &kit->application);
    CHECK(test, kit_instance(kit, &TALLY_ROLL)->module == kit_instance(kit, &(evwire_place){0, 0, 1})->module);
}

static void t_shared_module_and_selector_names_take_the_system(ctest_t *test) {
    kit_app *kit = kit_money();
    kit_module *book = kit_module_named(kit, "money.sales_book");
    book->module.name = "bank.sales_book";
    found(test, kit, (expect_report){EVWIRE_NAME, 0, NONE, 0, NONE, NONE});
    book->module.name = "money.sales_book";
    book->selectors[0].name = "bank.totals";
    found(test, kit, (expect_report){EVWIRE_NAME, 0, NONE, 0, NONE, 0});
    book->selectors[0].name = "money.totals";
    expect_passes(test, &kit->application);
}

static void t_selector_names_take_the_module_prefix(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->selectors[1].name = "kiosk.roster";
    found(test, kit, (expect_report){EVWIRE_NAME, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->selectors[1].name = "desk";
    found(test, kit, (expect_report){EVWIRE_NAME, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->selectors[1].name = "desk.roster";
    expect_passes(test, &kit->application);
}

static void t_two_systems_or_two_subsystems_with_one_name(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_system(kit, DEMO_TALLY)->name = "kiosk";
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, DEMO_TALLY, NONE, NONE, NONE, DEMO_KIOSK});
    kit_system(kit, DEMO_TALLY)->name = "tally";
    expect_passes(test, &kit->application);
    kit = kit_money();
    renamed_catalog = evwire_bank_catalog;
    renamed_catalog.name = "money.money";
    kit_subsystem(kit, 0, 1)->catalog = &renamed_catalog;
    kit_subsystem(kit, 0, 1)->name = "money";
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, 0, 1, NONE, NONE, 0});
}

static void t_module_twice_in_one_subsystem(ctest_t *test) {
    kit_app *kit = kit_demo();
    ev_instance *roll = kit_instance(kit, &TALLY_ROLL);
    const ev_instance saved = *roll;
    *roll = *kit_instance(kit, &TALLY_COUNTER);
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, DEMO_TALLY, 0, 1, NONE, 0});
    module_copy = evwire_counter_module;
    roll->module = &module_copy;
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, DEMO_TALLY, 0, 1, NONE, 0});
    *roll = saved;
    expect_passes(test, &kit->application);
}

static void t_selector_twice_in_one_subsystem(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    ev_instance *third = kit_instance(kit, &(evwire_place){DEMO_TALLY, 0, 2});
    desk->selectors[1].name = "desk.book";
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->selectors[1].name = "desk.roster";
    module_copy = evwire_counter_module;
    module_copy.name = "counts.mirror";
    *third = (ev_instance){.module = &module_copy, .state = spare_state, .state_bytes = COUNTER_STATE_BYTES};
    kit_subsystem(kit, DEMO_TALLY, 0)->instance_count = 3;
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, DEMO_TALLY, 0, 2, NONE, 0});
    kit_subsystem(kit, DEMO_TALLY, 0)->instance_count = 2;
    expect_passes(test, &kit->application);
}

static void t_shared_selector_or_module_named_twice(ctest_t *test) {
    kit_app *kit = kit_money();
    kit_module *book = kit_module_named(kit, "money.sales_book");
    book->selectors[0].name = "money.book";
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, 0, NONE, 0, NONE, 0});
    book->selectors[0].name = "money.totals";
    expect_passes(test, &kit->application);
    kit->copies[0].shared[1] = kit->copies[0].shared[0];
    kit_system(kit, 0)->shared_count = 2;
    found(test, kit, (expect_report){EVWIRE_NAME_TWICE, 0, NONE, 1, NONE, 0});
}

static void t_module_name_clash_shared_against_subsystem(ctest_t *test) {
    kit_app *kit = kit_money();
    ev_instance *shared = kit_instance(kit, &MONEY_SHARED);
    const ev_module *book = shared->module;
    shared->module = &evwire_money_sales_shared_module;
    found(test, kit, (expect_report){EVWIRE_MODULE_CLASH, 0, NONE, 0, NONE, 0});
    shared->module = book;
    expect_passes(test, &kit->application);
}

static void t_module_name_clash_across_subsystems(ctest_t *test) {
    kit_app *kit = kit_money();
    ev_instance *roll = kit_instance(kit, &BANK_ROLL);
    const ev_module *generic = roll->module;
    module_copy = evwire_roll_module;
    roll->module = &module_copy;
    found(test, kit, (expect_report){EVWIRE_MODULE_CLASH, 0, 1, 0, NONE, 1});
    roll->module = generic;
    expect_passes(test, &kit->application);
}

CTEST_SUITE("evwire_names",
            {"system_and_subsystem_names_break_grammar", t_system_and_subsystem_names_break_grammar},
            {"subsystem_named_unlike_its_catalog", t_subsystem_named_unlike_its_catalog},
            {"subsystem_named_like_a_listed_library", t_subsystem_named_like_a_listed_library},
            {"module_names_and_their_prefix", t_module_names_and_their_prefix},
            {"generic_module_needs_its_library_listed", t_generic_module_needs_its_library_listed},
            {"shared_module_and_selector_names_take_the_system", t_shared_module_and_selector_names_take_the_system},
            {"selector_names_take_the_module_prefix", t_selector_names_take_the_module_prefix},
            {"two_systems_or_two_subsystems_with_one_name", t_two_systems_or_two_subsystems_with_one_name},
            {"module_twice_in_one_subsystem", t_module_twice_in_one_subsystem},
            {"selector_twice_in_one_subsystem", t_selector_twice_in_one_subsystem},
            {"shared_selector_or_module_named_twice", t_shared_selector_or_module_named_twice},
            {"module_name_clash_shared_against_subsystem", t_module_name_clash_shared_against_subsystem},
            {"module_name_clash_across_subsystems", t_module_name_clash_across_subsystems})
