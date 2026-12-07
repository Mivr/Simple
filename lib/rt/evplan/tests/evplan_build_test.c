#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/expect.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"
#include "lib/rt/evreach/evreach.h"

typedef struct skewed_refs {
    _Alignas(8) uint16_t pad;
    evplan_ref refs[BOX_REFS];
} skewed_refs;

static evplan loose_plan;
static evplan_kind loose_kinds[BOX_KINDS];
static evplan_instance loose_instances[BOX_INSTANCES];
static skewed_refs skewed;
static _Alignas(8) evplan_ref loose_refs[BOX_REFS];

static evplan_args loose_args(const ev_application *application) {
    evplan_args args = {.application = application, .mode = EVWIRE_STRICT};
    args.tables = (evplan_tables){loose_kinds, BOX_KINDS, loose_refs, BOX_REFS, loose_instances, BOX_INSTANCES};
    return args;
}

static void check_clean_report(ctest_t *test, const evwire_report *report) {
    CHECK_EQ_I64(test, report->finding, EVWIRE_OK);
    CHECK_EQ_U64(test, report->system, EVWIRE_NONE);
    CHECK_EQ_U64(test, report->kind, EVWIRE_NONE);
    CHECK_EQ_U64(test, report->other, EVWIRE_NONE);
    CHECK_EQ_U64(test, report->bytes + report->limit, 0);
}

static void t_demo_builds_in_both_modes(ctest_t *test) {
    expect_result(test, &evplan_demo_application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK(test, box_plan()->built);
    CHECK_EQ_U64(test, evplan_system_count(box_plan()), 2);
    check_clean_report(test, box_report());
    expect_result(test, &evplan_demo_application, EVWIRE_BENCH, EVPLAN_OK);
    CHECK_EQ_I64(test, box_plan()->mode, EVWIRE_BENCH);
}

static void t_build_refuses_null_arguments(ctest_t *test) {
    evplan_args args = loose_args(&evplan_demo_application);
    evwire_report report;
    memset(&report, 0x5A, sizeof report);
    CHECK_EQ_I64(test, evplan_build(NULL, &args, &report), EVPLAN_ARG);
    check_clean_report(test, &report);
    CHECK_EQ_I64(test, evplan_build(&loose_plan, NULL, &report), EVPLAN_ARG);
    args.application = NULL;
    CHECK_EQ_I64(test, evplan_build(&loose_plan, &args, NULL), EVPLAN_ARG);
    CHECK(test, !loose_plan.built);
}

static void t_build_refuses_a_null_table_with_a_capacity(ctest_t *test) {
    evplan_args args = loose_args(&evplan_demo_application);
    args.tables.kinds = NULL;
    CHECK_EQ_I64(test, evplan_build(&loose_plan, &args, NULL), EVPLAN_ARG);
    args = loose_args(&evplan_demo_application);
    args.tables.instances = NULL;
    CHECK_EQ_I64(test, evplan_build(&loose_plan, &args, NULL), EVPLAN_ARG);
    args.tables = (evplan_tables){NULL, 0, NULL, 0, NULL, 0};
    CHECK_EQ_I64(test, evplan_build(&loose_plan, &args, NULL), EVPLAN_MEMORY);
}

static void t_build_refuses_a_table_that_is_not_8_aligned(ctest_t *test) {
    evplan_args args = loose_args(&evplan_demo_application);
    CHECK_EQ_I64(test, evplan_build(&loose_plan, &args, NULL), EVPLAN_OK);
    args.tables.refs = skewed.refs;
    CHECK(test, (uintptr_t)skewed.refs % 8 != 0);
    CHECK_EQ_I64(test, evplan_build(&loose_plan, &args, NULL), EVPLAN_ARG);
}

static void t_build_refuses_each_table_one_short(ctest_t *test) {
    plan_box *box = box_open();
    evplan_counts caps;
    CHECK(test, evplan_need(&evplan_demo_application, &box->need));
    caps = box->need;
    caps.kinds--;
    CHECK_EQ_I64(test, box_build_with(&evplan_demo_application, EVWIRE_STRICT, &caps), EVPLAN_MEMORY);
    caps = box->need;
    caps.refs--;
    CHECK_EQ_I64(test, box_build_with(&evplan_demo_application, EVWIRE_STRICT, &caps), EVPLAN_MEMORY);
    caps = box->need;
    caps.instances--;
    CHECK_EQ_I64(test, box_build_with(&evplan_demo_application, EVWIRE_STRICT, &caps), EVPLAN_MEMORY);
    CHECK(test, box_tables_untouched());
    check_clean_report(test, box_report());
}

static void expect_same_report(ctest_t *test, const ev_application *application, evwire_mode mode) {
    evwire_args args = {.application = application, .mode = mode};
    evwire_report reach;
    evwire_finding finding = evreach_check(&args, &reach);
    const evwire_report *report = box_report();
    CHECK(test, finding != EVWIRE_OK);
    CHECK_EQ_I64(test, box_build(application, mode), EVPLAN_WIRING);
    CHECK_EQ_I64(test, report->finding, finding);
    CHECK_EQ_U64(test, report->system, reach.system);
    CHECK_EQ_U64(test, report->subsystem, reach.subsystem);
    CHECK_EQ_U64(test, report->instance, reach.instance);
    CHECK_EQ_U64(test, report->kind, reach.kind);
    CHECK_EQ_U64(test, report->other, reach.other);
    CHECK_EQ_U64(test, report->bytes, reach.bytes);
    CHECK_EQ_U64(test, report->limit, reach.limit);
    CHECK(test, box_tables_untouched());
}

static void t_build_reports_an_evwire_finding_unchanged(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    evplan_kit_module_named(kit, "desk.desk")->handlers[0].least = 4;
    expect_same_report(test, &kit->application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_ENTRY_MISMATCH);
    expect_same_report(test, &kit->application, EVWIRE_BENCH);
}

static void t_build_reports_an_evreach_finding_unchanged(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    kit->routes[0] = kit->routes[3];
    kit->application.route_count = 3;
    expect_same_report(test, &kit->application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_CROSS_WITHOUT_LINK);
    kit = evplan_kit_demo();
    evplan_kit_module_named(kit, "desk.desk")->reads[1].bytes = 8;
    expect_same_report(test, &kit->application, EVWIRE_BENCH);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_READ_SIZE);
}

static void t_result_names_are_stable(ctest_t *test) {
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_OK), "ok");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_ARG), "argument");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_MEMORY), "memory");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_WIRING), "wiring");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_STATE_SHARED), "state-shared");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_ROUTED_UNREAD), "routed-without-reader");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_ROUTE_UNFED), "route-without-source");
    CHECK_EQ_STR(test, evplan_result_name(EVPLAN_FOREIGN_INPUT), "foreign-input-without-route");
    CHECK_EQ_STR(test, evplan_result_name((evplan_rc)(EVPLAN_FOREIGN_INPUT + 1)), "unknown-result");
    CHECK_EQ_STR(test, evplan_result_name((evplan_rc)-1), "unknown-result");
}

static void t_failed_build_leaves_accessors_empty(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    plan_box *box;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_system_count(box_plan()), 2);
    box = box_open();
    CHECK(test, evplan_need(&kit->application, &box->need));
    CHECK_EQ_I64(test, box_build_with(&kit->application, EVWIRE_STRICT, &box->need), EVPLAN_OK);
    kit->routes[0] = kit->routes[3];
    kit->application.route_count = 3;
    CHECK_EQ_I64(test, box_build_with(&kit->application, EVWIRE_STRICT, &box->need), EVPLAN_WIRING);
    expect_plan_empty(test, box_plan());
    expect_plan_empty(test, NULL);
}

static void t_build_writes_only_what_need_counts(ctest_t *test) {
    expect_result(test, &evplan_demo_application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &evplan_fleet_application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &evplan_ledger_application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &evplan_wide_application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &chain_application, EVWIRE_BENCH, EVPLAN_OK);
    expect_result(test, &chain_application, EVWIRE_STRICT, EVPLAN_WIRING);
}

CTEST_SUITE("evplan_build",
            {"demo_builds_in_both_modes", t_demo_builds_in_both_modes},
            {"build_refuses_null_arguments", t_build_refuses_null_arguments},
            {"build_refuses_a_null_table_with_a_capacity", t_build_refuses_a_null_table_with_a_capacity},
            {"build_refuses_a_table_that_is_not_8_aligned", t_build_refuses_a_table_that_is_not_8_aligned},
            {"build_refuses_each_table_one_short", t_build_refuses_each_table_one_short},
            {"build_reports_an_evwire_finding_unchanged", t_build_reports_an_evwire_finding_unchanged},
            {"build_reports_an_evreach_finding_unchanged", t_build_reports_an_evreach_finding_unchanged},
            {"result_names_are_stable", t_result_names_are_stable},
            {"failed_build_leaves_accessors_empty", t_failed_build_leaves_accessors_empty},
            {"build_writes_only_what_need_counts", t_build_writes_only_what_need_counts})
