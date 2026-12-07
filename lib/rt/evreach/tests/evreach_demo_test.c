#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evreach/tests/expect.h"
#include "lib/rt/evreach/tests/fixtures/fixtures.h"
#include "lib/rt/evreach/tests/kit.h"

enum { NONE = EVWIRE_NONE };

static void same_report(ctest_t *test, const evwire_report *left, const evwire_report *right) {
    CHECK_EQ_I64(test, left->finding, right->finding);
    CHECK_EQ_U64(test, left->system, right->system);
    CHECK_EQ_U64(test, left->subsystem, right->subsystem);
    CHECK_EQ_U64(test, left->instance, right->instance);
    CHECK_EQ_U64(test, left->kind, right->kind);
    CHECK_EQ_U64(test, left->other, right->other);
    CHECK_EQ_U64(test, left->bytes, right->bytes);
    CHECK_EQ_U64(test, left->limit, right->limit);
    CHECK_EQ_I64(test, left->catalog.result, right->catalog.result);
}

static void same_as_wiring(ctest_t *test, const ev_application *application, evwire_finding finding) {
    evwire_args args = {.application = application, .mode = EVWIRE_STRICT};
    evwire_report wired;
    evwire_report reached;
    CHECK_EQ_I64(test, evwire_check(&args, &wired), finding);
    CHECK_EQ_I64(test, evreach_check(&args, &reached), finding);
    same_report(test, &wired, &reached);
}

static void t_worked_application_of_section_4_passes(ctest_t *test) {
    evwire_args args = {.application = &evreach_demo_application, .mode = EVWIRE_STRICT};
    evreach_expect_passes(test, &evreach_demo_application);
    CHECK_EQ_I64(test, evreach_check(&args, NULL), EVWIRE_OK);
    evreach_expect_passes(test, &evreach_kit_demo()->application);
}

static void t_fleet_with_one_to_many_and_many_to_one_routes_passes(ctest_t *test) {
    evreach_expect_passes(test, &fleet_application);
    evreach_expect_passes(test, &kit_fleet()->application);
}

static void t_ledger_with_system_scope_reads_passes(ctest_t *test) {
    evreach_expect_passes(test, &ledger_application);
    evreach_expect_passes(test, &kit_ledger()->application);
}

static void t_report_fully_written_on_pass(ctest_t *test) {
    evwire_report report = expect_report_of(&evreach_demo_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, report.system & report.subsystem & report.instance & report.kind & report.other, NONE);
    CHECK_EQ_U64(test, report.bytes + report.limit, 0);
    CHECK_EQ_I64(test, report.catalog.result, EVCAT_OK);
    CHECK_EQ_U64(test, report.catalog.entry & report.catalog.field, EVCAT_NO_INDEX);
    CHECK(test, !report.catalog.in_tail);
}

static void t_report_fully_written_on_finding(ctest_t *test) {
    kit_app *kit = kit_ledger();
    evwire_report report;
    evreach_kit_module_named(kit, "bank.teller")->reads[0].selector = "bank.nowhere";
    report = expect_report_of(&kit->application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, report.finding, EVWIRE_UNKNOWN_SELECTOR);
    CHECK_EQ_U64(test, report.kind, NONE);
    CHECK_EQ_U64(test, report.bytes + report.limit, 0);
    CHECK_EQ_I64(test, report.catalog.result, EVCAT_OK);
    CHECK_EQ_U64(test, report.catalog.entry & report.catalog.field, EVCAT_NO_INDEX);
}

static void t_arg_for_missing_args_application_or_mode(ctest_t *test) {
    evwire_args args = {.application = NULL, .mode = EVWIRE_STRICT};
    evwire_report report;
    memset(&report, 0x5A, sizeof report);
    CHECK_EQ_I64(test, evreach_check(NULL, &report), EVWIRE_ARG);
    CHECK_EQ_I64(test, report.finding, EVWIRE_ARG);
    CHECK_EQ_U64(test, report.system & report.subsystem & report.instance & report.kind & report.other, NONE);
    CHECK_EQ_I64(test, evreach_check(&args, &report), EVWIRE_ARG);
    args.application = &evreach_demo_application;
    args.mode = (evwire_mode)7;
    CHECK_EQ_I64(test, evreach_check(&args, &report), EVWIRE_ARG);
    CHECK_EQ_I64(test, evreach_check(NULL, NULL), EVWIRE_ARG);
}

static void t_application_wiring_refuses_is_not_walked(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *teller = evreach_kit_module_named(kit, "bank.teller");
    teller->reads[0].selector = "bank.nowhere";
    teller->handlers[0].handle = NULL;
    same_as_wiring(test, &kit->application, EVWIRE_ARG);
    teller->handlers[0].handle = evreach_fix_handle;
    teller->handlers[0].kind = BANK_PAID + 7;
    same_as_wiring(test, &kit->application, EVWIRE_UNKNOWN_KIND);
    teller->handlers[0].kind = BANK_PAID;
    teller->module.handlers = NULL;
    same_as_wiring(test, &kit->application, EVWIRE_ARG);
    teller->module.handlers = teller->handlers;
    evreach_expect_found(test, &kit->application,
                 &(expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM, 0, NONE, 0});
}

static void t_null_lists_are_refused_before_any_walk(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    evreach_kit_system(kit, DEMO_KIOSK)->outlets = NULL;
    same_as_wiring(test, &kit->application, EVWIRE_ARG);
    evreach_kit_system(kit, DEMO_KIOSK)->outlets = kit->copies[DEMO_KIOSK].outlets;
    kit->application.routes = NULL;
    same_as_wiring(test, &kit->application, EVWIRE_ARG);
    kit->application.routes = kit->routes;
    evreach_kit_module_named(kit, "desk.desk")->module.reads = NULL;
    same_as_wiring(test, &kit->application, EVWIRE_ARG);
    evreach_kit_module_named(kit, "desk.desk")->module.reads = evreach_kit_module_named(kit, "desk.desk")->reads;
    evreach_expect_passes(test, &kit->application);
}

static void t_order_earlier_finding_reported_first(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit_module *desk = evreach_kit_module_named(kit, "desk.desk");
    desk->reads[1].selector = "desk.nowhere";
    kit->routes[1].from = 2;
    desk->selectors[1].fold_count = 0;
    evreach_expect_found(test, &kit->application, &(expect_report){EVWIRE_UNKNOWN_SELECTOR, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->reads[1].selector = "desk.roster";
    evreach_expect_found(test, &kit->application, &(expect_report){EVWIRE_ROUTE, 2, NONE, NONE, COUNTS_ADDED, 1});
    kit->routes[1].from = DEMO_TALLY;
    evreach_expect_found(test, &kit->application,
                 &(expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, 0, 1, DESK_ROLL_PRESENT, 0});
    desk->selectors[1].fold_count = 1;
    evreach_expect_passes(test, &kit->application);
}

static void t_order_inside_a_finding_follows_the_walk(ctest_t *test) {
    kit_app *kit = kit_ledger();
    evreach_kit_module_named(kit, "bank.teller")->reads[1].selector = "bank.nowhere";
    evreach_kit_module_named(kit, "money.sales")->reads[1].selector = "money.nowhere";
    evreach_expect_found(test, &kit->application,
                 &(expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, LEDGER_MONEY_SUBSYSTEM, 0, NONE, 1});
    evreach_kit_module_named(kit, "money.sales")->reads[1].selector = "money.totals";
    evreach_expect_found(test, &kit->application,
                 &(expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM, 0, NONE, 1});
}

static void t_bench_mode_skips_findings_21_and_22(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    const expect_report clean = {EVWIRE_OK, NONE, NONE, NONE, NONE, NONE};
    kit->routes[0] = evreach_demo_application.routes[3];
    kit->application.route_count = 3;
    evreach_expect_found(test, &kit->application,
                 &(expect_report){EVWIRE_CROSS_WITHOUT_LINK, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 0});
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH, &clean);
    kit = evreach_kit_demo();
    evreach_kit_module_named(kit, "desk.desk")->module.handler_count = 2;
    evreach_expect_found(test, &kit->application,
                 &(expect_report){EVWIRE_NO_SUBSCRIBER, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_REFUSED, 2});
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH, &clean);
}

static void t_bench_mode_still_runs_findings_17_to_20(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    kit->routes[1].into = 9;
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH,
                &(expect_report){EVWIRE_ROUTE, 9, NONE, NONE, FOREIGN_COUNTS_ADDED, 1});
    kit->routes[1].into = DEMO_KIOSK;
    evreach_kit_module_named(kit, "counts.counter")->reads[0].bytes = 8;
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH,
                &(expect_report){EVWIRE_READ_SIZE, DEMO_TALLY, 0, 0, NONE, 0});
}

CTEST_SUITE("evreach_demo",
            {"worked_application_of_section_4_passes", t_worked_application_of_section_4_passes},
            {"fleet_with_one_to_many_and_many_to_one_routes_passes",
             t_fleet_with_one_to_many_and_many_to_one_routes_passes},
            {"ledger_with_system_scope_reads_passes", t_ledger_with_system_scope_reads_passes},
            {"report_fully_written_on_pass", t_report_fully_written_on_pass},
            {"report_fully_written_on_finding", t_report_fully_written_on_finding},
            {"arg_for_missing_args_application_or_mode", t_arg_for_missing_args_application_or_mode},
            {"application_wiring_refuses_is_not_walked", t_application_wiring_refuses_is_not_walked},
            {"null_lists_are_refused_before_any_walk", t_null_lists_are_refused_before_any_walk},
            {"order_earlier_finding_reported_first", t_order_earlier_finding_reported_first},
            {"order_inside_a_finding_follows_the_walk", t_order_inside_a_finding_follows_the_walk},
            {"bench_mode_skips_findings_21_and_22", t_bench_mode_skips_findings_21_and_22},
            {"bench_mode_still_runs_findings_17_to_20", t_bench_mode_still_runs_findings_17_to_20})
