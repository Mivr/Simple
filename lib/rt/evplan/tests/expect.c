#include "lib/rt/evplan/tests/expect.h"

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evreach/evreach.h"

void expect_result(ctest_t *test, const ev_application *application, evwire_mode mode, evplan_rc result) {
    CHECK_EQ_STR(test, evplan_result_name(box_build(application, mode)), evplan_result_name(result));
    CHECK(test, box_guards_hold());
}

void evplan_expect_wiring_passes(ctest_t *test, const ev_application *application, evwire_mode mode) {
    evwire_args args = {.application = application, .mode = mode};
    CHECK_EQ_I64(test, evreach_check(&args, NULL), EVWIRE_OK);
}

void expect_refused(ctest_t *test, const ev_application *application, evplan_rc result, const expect_report *expect) {
    const evwire_report *report = box_report();
    expect_result(test, application, EVWIRE_STRICT, result);
    CHECK_EQ_I64(test, report->finding, expect->finding);
    CHECK_EQ_U64(test, report->system, expect->system);
    CHECK_EQ_U64(test, report->subsystem, expect->subsystem);
    CHECK_EQ_U64(test, report->instance, expect->instance);
    CHECK_EQ_U64(test, report->kind, expect->kind);
    CHECK_EQ_U64(test, report->other, expect->other);
    CHECK_EQ_U64(test, report->bytes, expect->bytes);
    CHECK_EQ_U64(test, report->limit, expect->limit);
    CHECK_EQ_I64(test, report->catalog.result, EVCAT_OK);
    CHECK(test, !box_plan()->built);
    expect_plan_empty(test, box_plan());
}

void expect_plan_empty(ctest_t *test, const evplan *plan) {
    uint32_t bytes = 7;
    CHECK_EQ_U64(test, evplan_system_count(plan), 0);
    CHECK(test, evplan_kind_of(plan, 0, EV_KIND_STARTED) == NULL);
    CHECK(test, evplan_ref_at(plan, 0) == NULL);
    CHECK_EQ_U64(test, evplan_instance_count(plan, 0), 0);
    CHECK(test, evplan_instance_at(plan, 0, 0) == NULL);
    CHECK_EQ_U64(test, evplan_selector_named(plan, 0, "roll.label"), EVPLAN_NONE);
    CHECK(test, evplan_state(plan, 0, 0, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, evplan_step_bytes(plan, 0), 0);
    CHECK_EQ_U64(test, evplan_largest_input(plan, 0), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, 0, EV_KIND_STARTED, false), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, 0, EV_KIND_STEP_REFUSED, true), 0);
}
