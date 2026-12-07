#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { NONE = EVWIRE_NONE, FINDINGS = EVWIRE_INBOX + 1 };

static const char *const FINDING_NAMES[FINDINGS] = {
    "ok", "declaration-malformed", "too-many", "name-malformed", "name-twice", "catalog-layout", "scope-taken",
    "entry-name-clash", "foreign-not-owned", "instance-malformed", "slot-unresolved", "kind-unknown",
    "entry-mismatch", "runtime-kind", "handler-twice", "internal-event-crosses-subsystem", "module-name-clash",
    "selector-unknown", "read-outside-subsystem", "read-size", "route-malformed", "cross-system-without-link",
    "event-without-subscriber", "cascade-cycle", "step-budget-exceeded", "inbox-too-small",
};

static ev_catalog wider_desk;

static void t_worked_application_of_section_4_passes(ctest_t *test) {
    evwire_args args = {.application = &evwire_demo_application, .mode = EVWIRE_STRICT};
    expect_passes(test, &evwire_demo_application);
    CHECK_EQ_I64(test, evwire_check(&args, NULL), EVWIRE_OK);
    expect_passes(test, &kit_demo()->application);
}

static void t_generic_module_in_two_subsystems_passes(ctest_t *test) {
    expect_passes(test, &money_application);
}

static void t_report_fully_written_on_pass(ctest_t *test) {
    evwire_args args = {.application = &evwire_demo_application, .mode = EVWIRE_STRICT};
    evwire_report report;
    memset(&report, 0x5A, sizeof report);
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.system & report.subsystem & report.instance & report.kind & report.other, NONE);
    CHECK_EQ_U64(test, report.bytes + report.limit, 0);
    CHECK_EQ_I64(test, expect_catalog_code(&report), EVCAT_OK);
    CHECK_EQ_U64(test, report.catalog.entry & report.catalog.field, EVCAT_NO_INDEX);
    CHECK(test, !report.catalog.in_tail);
}

static void t_arg_for_missing_args_application_or_mode(ctest_t *test) {
    evwire_args args = {.application = NULL, .mode = EVWIRE_STRICT};
    evwire_report report;
    memset(&report, 0x5A, sizeof report);
    CHECK_EQ_I64(test, evwire_check(NULL, &report), EVWIRE_ARG);
    CHECK_EQ_U64(test, report.system & report.subsystem & report.instance & report.kind & report.other, NONE);
    CHECK_EQ_U64(test, report.bytes + report.limit, 0);
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_ARG);
    args.application = &evwire_demo_application;
    args.mode = (evwire_mode)7;
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_ARG);
    CHECK_EQ_I64(test, evwire_check(NULL, NULL), EVWIRE_ARG);
}

static void t_finding_names_of_all_25(ctest_t *test) {
    for (int finding = 0; finding < FINDINGS; finding++) {
        CHECK_EQ_STR(test, evwire_finding_name((evwire_finding)finding), FINDING_NAMES[finding]);
    }
    CHECK_EQ_STR(test, evwire_finding_name((evwire_finding)FINDINGS), "unknown-finding");
    CHECK_EQ_STR(test, evwire_finding_name((evwire_finding)-1), "unknown-finding");
}

static void t_finding_values_equal_their_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, EVWIRE_ARG, 1);
    CHECK_EQ_I64(test, EVWIRE_INTERNAL_CROSSES, 15);
    CHECK_EQ_I64(test, EVWIRE_MODULE_CLASH, 16);
    CHECK_EQ_I64(test, EVWIRE_UNKNOWN_SELECTOR, 17);
    CHECK_EQ_I64(test, EVWIRE_NO_SUBSCRIBER, 22);
    CHECK_EQ_I64(test, EVWIRE_INBOX, 25);
    CHECK_EQ_U64(test, EVWIRE_NONE, 0xFFFF);
}

static void t_kind_entry_per_scope(ctest_t *test) {
    const ev_application *demo = &evwire_demo_application;
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, EV_KIND_STARTED) == &ev_rt_started_entry);
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, DESK_ANSWER) == &evwire_desk_answer_entry);
    CHECK(test, evwire_kind_entry(demo, DEMO_TALLY, COUNTS_ADD) == &evwire_counts_add_entry);
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED) == &evwire_counts_refused_entry);
}

static void t_kind_entry_null_for_kinds_without_entry(ctest_t *test) {
    const ev_application *demo = &evwire_demo_application;
    CHECK(test, evwire_kind_entry(demo, DEMO_TALLY, FOREIGN_COUNTS_ADD) == NULL);
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, SLOT_FIRST) == NULL);
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, DESK_ROLL_PRESENT + 1) == NULL);
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, 2 * EV_SCOPE_KINDS) == NULL);
    CHECK(test, evwire_kind_entry(demo, 2, COUNTS_ADD) == NULL);
    CHECK(test, evwire_kind_entry(NULL, DEMO_KIOSK, COUNTS_ADD) == NULL);
    CHECK(test, evwire_kind_entry(demo, DEMO_KIOSK, EV_NO_KIND) == NULL);
}

static void t_instance_by_place(ctest_t *test) {
    const evwire_place roll = {.system = DEMO_TALLY, .subsystem = 0, .instance = 1};
    const evwire_place shared = {.system = 0, .subsystem = NONE, .instance = 0};
    const evwire_place outside[] = {{2, 0, 0}, {0, 1, 0}, {0, 0, 2}, {0, NONE, 0}};
    CHECK(test, evwire_instance(&evwire_demo_application, &roll)->module == &evwire_roll_module);
    CHECK(test, evwire_instance(&money_application, &shared)->module == &money_sales_book_module);
    for (size_t index = 0; index < sizeof outside / sizeof outside[0]; index++) {
        CHECK(test, evwire_instance(&evwire_demo_application, &outside[index]) == NULL);
    }
    CHECK(test, evwire_instance(&evwire_demo_application, NULL) == NULL);
    CHECK(test, evwire_instance(NULL, &roll) == NULL);
}

static void t_slot_kind_of_each_demo_instance(ctest_t *test) {
    const evwire_place desk = {.system = DEMO_KIOSK, .subsystem = 0, .instance = 0};
    const evwire_place tally_roll = {.system = DEMO_TALLY, .subsystem = 0, .instance = 1};
    const evwire_place shared = {.system = 0, .subsystem = NONE, .instance = 0};
    CHECK_EQ_U64(test, evwire_slot_kind(&evwire_demo_application, &desk, 0), FOREIGN_COUNTS_ADD);
    CHECK_EQ_U64(test, evwire_slot_kind(&evwire_demo_application, &desk, 2), FOREIGN_COUNTS_REFUSED);
    CHECK_EQ_U64(test, evwire_slot_kind(&evwire_demo_application, &desk, 3), EV_NO_KIND);
    CHECK_EQ_U64(test, evwire_slot_kind(&evwire_demo_application, &tally_roll, 0), COUNTS_ROLL_PRESENT);
    CHECK_EQ_U64(test, evwire_slot_kind(&money_application, &shared, 0), EV_NO_KIND);
    CHECK_EQ_U64(test, evwire_slot_kind(NULL, &desk, 0), EV_NO_KIND);
}

static void t_slot_resolution_order_bind_own_foreign(ctest_t *test) {
    const evwire_place desk = {.system = DEMO_KIOSK, .subsystem = 0, .instance = 0};
    kit_app *kit = kit_demo();
    const ev_entry *entries[] = {&evwire_desk_ask_entry, &evwire_desk_waiting_entry, &evwire_desk_answer_entry, &evwire_roll_present_entry,
                                 &evwire_counts_add_entry};
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &desk, 0), FOREIGN_COUNTS_ADD);
    wider_desk = evwire_desk_catalog;
    wider_desk.entries = entries;
    wider_desk.entry_count = 5;
    kit_subsystem(kit, DEMO_KIOSK, 0)->catalog = &wider_desk;
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &desk, 0), FIX_SCOPE_BASE + 4);
    kit_binds(kit, &desk)[0] = (ev_bind){.slot = 0, .kind = FOREIGN_COUNTS_ADD};
    kit_instance(kit, &desk)->bind_count = 1;
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &desk, 0), FOREIGN_COUNTS_ADD);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &desk, 1), FOREIGN_COUNTS_ADDED);
}

static void t_order_two_faults_first_reported(ctest_t *test) {
    kit_app *kit = kit_demo();
    const expect_report arg = {EVWIRE_ARG, DEMO_TALLY, 0, 0, COUNTS_ADD, 0};
    const expect_report runtime = {EVWIRE_RUNTIME_KIND, DEMO_TALLY, NONE, NONE, EV_KIND_STARTED, 3};
    kit->routes[3] = (ev_route){DEMO_TALLY, EV_KIND_STARTED, DEMO_KIOSK, EV_KIND_STARTED, &ev_rt_started_entry,
                                false};
    kit_module_named(kit, "counts.counter")->handlers[0].handle = NULL;
    expect_found(test, &kit->application, &arg);
    kit_module_named(kit, "counts.counter")->handlers[0].handle = fix_handle;
    expect_found(test, &kit->application, &runtime);
    kit->routes[3] = evwire_demo_application.routes[3];
    expect_passes(test, &kit->application);
}

static void t_bench_mode_skips_strict_only_findings(ctest_t *test) {
    kit_app *kit = kit_demo();
    const expect_report foreign = {EVWIRE_FOREIGN, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_ADD, NONE};
    const expect_report clean = {EVWIRE_OK, NONE, NONE, NONE, NONE, NONE};
    kit->application.system_count = 1;
    kit->application.route_count = 0;
    expect_mode(test, &kit->application, EVWIRE_STRICT, &foreign);
    expect_mode(test, &kit->application, EVWIRE_BENCH, &clean);
}

CTEST_SUITE("evwire_demo",
            {"worked_application_of_section_4_passes", t_worked_application_of_section_4_passes},
            {"generic_module_in_two_subsystems_passes", t_generic_module_in_two_subsystems_passes},
            {"report_fully_written_on_pass", t_report_fully_written_on_pass},
            {"arg_for_missing_args_application_or_mode", t_arg_for_missing_args_application_or_mode},
            {"finding_names_of_all_25", t_finding_names_of_all_25},
            {"finding_values_equal_their_numbers", t_finding_values_equal_their_numbers},
            {"kind_entry_per_scope", t_kind_entry_per_scope},
            {"kind_entry_null_for_kinds_without_entry", t_kind_entry_null_for_kinds_without_entry},
            {"instance_by_place", t_instance_by_place},
            {"slot_kind_of_each_demo_instance", t_slot_kind_of_each_demo_instance},
            {"slot_resolution_order_bind_own_foreign", t_slot_resolution_order_bind_own_foreign},
            {"order_two_faults_first_reported", t_order_two_faults_first_reported},
            {"bench_mode_skips_strict_only_findings", t_bench_mode_skips_strict_only_findings})
