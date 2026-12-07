#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { NONE = EVWIRE_NONE, FOREIGN_FOURTH = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3 };

static ev_catalog catalog_copy;
static ev_entry entry_clone;
static const ev_entry *foreign_list[4];

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    expect_found(test, &kit->application, &expect);
}

static void catalog_found(ctest_t *test, const kit_app *kit, evcat_rc code, uint16_t entry) {
    evwire_args args = {.application = &kit->application, .mode = EVWIRE_STRICT};
    evwire_report report;
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_CATALOG);
    CHECK_EQ_I64(test, expect_catalog_code(&report), code);
    CHECK_EQ_U64(test, report.catalog.entry, entry);
}

static void foreign_with_fourth(const ev_entry *fourth) {
    foreign_list[0] = &evwire_counts_add_entry;
    foreign_list[1] = &evwire_counts_added_entry;
    foreign_list[2] = &evwire_counts_refused_entry;
    foreign_list[3] = fourth;
    catalog_copy = kiosk_foreign_catalog;
    catalog_copy.entries = foreign_list;
    catalog_copy.entry_count = 4;
}

static void t_catalog_layout_of_a_subsystem_catalog(ctest_t *test) {
    kit_app *kit = kit_demo();
    catalog_copy = evwire_counts_catalog;
    catalog_copy.entry_count = 0;
    kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_CATALOG, DEMO_TALLY, 0, NONE, NONE, NONE});
    catalog_found(test, kit, EVCAT_TOO_MANY, EVCAT_NO_INDEX);
    kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &evwire_counts_catalog;
    expect_passes(test, &kit->application);
}

static void t_catalog_layout_reports_the_entry(ctest_t *test) {
    kit_app *kit = kit_demo();
    catalog_copy = evwire_counts_catalog;
    catalog_copy.library_count = 0;
    catalog_copy.libraries = NULL;
    kit_subsystem(kit, DEMO_TALLY, 0)->instance_count = 1;
    kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_CATALOG, DEMO_TALLY, 0, NONE, NONE, NONE});
    catalog_found(test, kit, EVCAT_LIBRARY, 3);
    kit_subsystem(kit, DEMO_TALLY, 0)->catalog = &evwire_counts_catalog;
    expect_passes(test, &kit->application);
}

static void t_catalog_layout_of_the_foreign_catalog(ctest_t *test) {
    kit_app *kit = kit_demo();
    catalog_copy = kiosk_foreign_catalog;
    catalog_copy.entry_count = 0;
    kit_system(kit, DEMO_KIOSK)->foreign = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_CATALOG, DEMO_KIOSK, NONE, NONE, NONE, NONE});
    catalog_found(test, kit, EVCAT_TOO_MANY, EVCAT_NO_INDEX);
    kit_system(kit, DEMO_KIOSK)->foreign = &kiosk_foreign_catalog;
    expect_passes(test, &kit->application);
}

static void t_scope_taken_by_two_subsystems(ctest_t *test) {
    kit_app *kit = kit_money();
    catalog_copy = evwire_bank_catalog;
    catalog_copy.scope = 1;
    kit_subsystem(kit, 0, 1)->catalog = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_SCOPE, 0, 1, NONE, NONE, 0});
    kit_subsystem(kit, 0, 1)->catalog = &evwire_bank_catalog;
    expect_passes(test, &kit->application);
}

static void t_scope_of_a_subsystem_catalog_outside_1_to_5(ctest_t *test) {
    kit_app *kit = kit_demo();
    ev_subsystem *added = kit_subsystem(kit, DEMO_KIOSK, 1);
    *added = (ev_subsystem){.name = "foreign", .catalog = &kiosk_foreign_catalog};
    kit_system(kit, DEMO_KIOSK)->subsystem_count = 2;
    found(test, kit, (expect_report){EVWIRE_SCOPE, DEMO_KIOSK, 1, NONE, NONE, NONE});
    *added = (ev_subsystem){.name = "shelf", .catalog = &evwire_roll_library};
    found(test, kit, (expect_report){EVWIRE_SCOPE, DEMO_KIOSK, 1, NONE, NONE, NONE});
    kit_system(kit, DEMO_KIOSK)->subsystem_count = 1;
    expect_passes(test, &kit->application);
}

static void t_scope_of_a_foreign_catalog_other_than_15(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_system(kit, DEMO_KIOSK)->foreign = &evwire_counts_catalog;
    found(test, kit, (expect_report){EVWIRE_SCOPE, DEMO_KIOSK, NONE, NONE, NONE, NONE});
    kit_system(kit, DEMO_KIOSK)->foreign = &kiosk_foreign_catalog;
    expect_passes(test, &kit->application);
}

static void t_entry_name_clash_between_two_objects(ctest_t *test) {
    kit_app *kit = kit_demo();
    const expect_report clean = {EVWIRE_OK, NONE, NONE, NONE, NONE, NONE};
    entry_clone = evwire_roll_present_entry;
    foreign_with_fourth(&entry_clone);
    kit_system(kit, DEMO_KIOSK)->foreign = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_ENTRY_CLASH, DEMO_KIOSK, NONE, NONE, FOREIGN_FOURTH, DESK_ROLL_PRESENT});
    foreign_list[3] = &evwire_roll_present_entry;
    expect_mode(test, &kit->application, EVWIRE_BENCH, &clean);
}

static void t_one_library_entry_in_two_subsystems_is_no_clash(ctest_t *test) {
    expect_passes(test, &money_application);
    CHECK(test, evwire_kind_entry(&money_application, 0, MONEY_ROLL_PRESENT) == &evwire_roll_present_entry);
    CHECK(test, evwire_kind_entry(&money_application, 0, BANK_ROLL_PRESENT) == &evwire_roll_present_entry);
}

static void t_foreign_entry_listed_by_its_own_system(ctest_t *test) {
    kit_app *kit = kit_demo();
    foreign_with_fourth(&evwire_roll_present_entry);
    kit_system(kit, DEMO_KIOSK)->foreign = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_FOREIGN, DEMO_KIOSK, NONE, NONE, FOREIGN_FOURTH, 0});
    kit_system(kit, DEMO_KIOSK)->foreign = &kiosk_foreign_catalog;
    expect_passes(test, &kit->application);
}

static void t_foreign_entry_owned_by_no_other_system(ctest_t *test) {
    kit_app *kit = kit_demo();
    entry_clone = evwire_counts_added_entry;
    entry_clone.name = "desk.extra";
    foreign_with_fourth(&entry_clone);
    kit_system(kit, DEMO_KIOSK)->foreign = &catalog_copy;
    found(test, kit, (expect_report){EVWIRE_FOREIGN, DEMO_KIOSK, NONE, NONE, FOREIGN_FOURTH, NONE});
    kit_system(kit, DEMO_KIOSK)->foreign = &kiosk_foreign_catalog;
    expect_passes(test, &kit->application);
}

CTEST_SUITE("evwire_catalogs",
            {"catalog_layout_of_a_subsystem_catalog", t_catalog_layout_of_a_subsystem_catalog},
            {"catalog_layout_reports_the_entry", t_catalog_layout_reports_the_entry},
            {"catalog_layout_of_the_foreign_catalog", t_catalog_layout_of_the_foreign_catalog},
            {"scope_taken_by_two_subsystems", t_scope_taken_by_two_subsystems},
            {"scope_of_a_subsystem_catalog_outside_1_to_5", t_scope_of_a_subsystem_catalog_outside_1_to_5},
            {"scope_of_a_foreign_catalog_other_than_15", t_scope_of_a_foreign_catalog_other_than_15},
            {"entry_name_clash_between_two_objects", t_entry_name_clash_between_two_objects},
            {"one_library_entry_in_two_subsystems_is_no_clash", t_one_library_entry_in_two_subsystems_is_no_clash},
            {"foreign_entry_listed_by_its_own_system", t_foreign_entry_listed_by_its_own_system},
            {"foreign_entry_owned_by_no_other_system", t_foreign_entry_owned_by_no_other_system})
