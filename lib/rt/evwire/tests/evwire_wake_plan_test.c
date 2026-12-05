#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/clockwork.h"
#include "lib/rt/evwire/tests/kit.h"

enum { PLAN_KINDS = 64, PLAN_REFS = 64, PLAN_INSTANCES = 8, EVENT_RECORD = 56, WAKE_RECORD = 56 };

static evplan the_plan;
static evplan_kind plan_kinds[PLAN_KINDS];
static evplan_ref plan_refs[PLAN_REFS];
static evplan_instance plan_instances[PLAN_INSTANCES];

static evplan_rc build(const ev_application *application, evwire_report *report) {
    evplan_counts need;
    evplan_args args = {.application = application, .mode = EVWIRE_STRICT};
    if (!evplan_need(application, &need)) return EVPLAN_MEMORY;
    if (need.kinds > PLAN_KINDS || need.refs > PLAN_REFS || need.instances > PLAN_INSTANCES) return EVPLAN_MEMORY;
    args.tables = (evplan_tables){.kinds = plan_kinds, .kind_cap = need.kinds, .refs = plan_refs,
                                  .ref_cap = need.refs, .instances = plan_instances, .instance_cap = need.instances};
    return evplan_build(&the_plan, &args, report);
}

static void t_the_cross_handler_gets_its_reference_and_bound(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    evwire_report report;
    const evplan_kind *event;
    CHECK_EQ_I64(test, build(&kit->application, &report), EVPLAN_OK);
    event = evplan_kind_of(&the_plan, WORK_VENUE, CALENDAR_EVENT);
    CHECK(test, event != NULL);
    if (event == NULL) return;
    CHECK_EQ_U64(test, event->handler_count, 1);
    CHECK_EQ_U64(test, event->fold_count, 1);
    CHECK_EQ_U64(test, evplan_ref_at(&the_plan, event->handlers)->instance, 0);
    CHECK_EQ_U64(test, evplan_ref_at(&the_plan, event->handlers)->row, 0);
    CHECK_EQ_U64(test, evplan_step_bound(&the_plan, WORK_VENUE, CALENDAR_EVENT, false), EVENT_RECORD + WAKE_RECORD);
}

static void t_the_cross_handler_gets_the_view_of_its_own_subsystem(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    evwire_report report;
    const evplan_instance *shifts;
    CHECK_EQ_I64(test, build(&kit->application, &report), EVPLAN_OK);
    shifts = evplan_instance_at(&the_plan, WORK_VENUE, 0);
    CHECK(test, shifts != NULL);
    if (shifts == NULL) return;
    CHECK_EQ_U64(test, shifts->scope, 2);
    CHECK_EQ_U64(test, shifts->view.base, 2 * EV_SCOPE_KINDS);
    CHECK_EQ_U64(test, shifts->view.slot_count, 2);
    CHECK_EQ_U64(test, shifts->view.slots[0], CALENDAR_EVENT);
    CHECK_EQ_U64(test, shifts->view.slots[1], STAFF_CLOCK_WAKE);
    CHECK_EQ_U64(test, shifts->view.read_count, 1);
    CHECK_EQ_U64(test, shifts->view.reads[0].bytes, WORK_SHIFTS_BYTES);
    CHECK_EQ_U64(test, shifts->module->scratch_bytes, 64);
}

static void t_the_plan_refuses_what_the_wiring_check_refuses(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = kit_module_named(kit, "staff.shifts");
    evwire_report report;
    shifts->emits[0][0] = (ev_emit){.kind = STAFF_ROSTER, .most = 1, .entry = &staff_roster_entry};
    CHECK_EQ_I64(test, build(&kit->application, &report), EVPLAN_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_SLOT);
    CHECK_EQ_U64(test, report.kind, CALENDAR_EVENT);
}

static bool folds_and_handles_one_slot(const kit_module *shifts) {
    return shifts->module.handler_count == 1 && shifts->handlers[0].kind == WORK_SLOT_EVENT &&
           shifts->folds[0][0].kind == WORK_SLOT_EVENT;
}

static void t_a_slot_folded_and_handled_only_to_wake_is_accepted(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    const evwire_place place = {.system = WORK_VENUE, .subsystem = WORK_STAFF, .instance = 0};
    evwire_report report;
    const evplan_kind *event;
    CHECK(test, folds_and_handles_one_slot(kit_module_named(kit, "staff.shifts")));
    CHECK_EQ_U64(test, kit_binds(kit, &place)[0].kind, CALENDAR_EVENT);
    expect_passes(test, &kit->application);
    CHECK_EQ_I64(test, build(&kit->application, &report), EVPLAN_OK);
    event = evplan_kind_of(&the_plan, WORK_VENUE, CALENDAR_EVENT);
    CHECK(test, event != NULL && event->handler_count == 1 && event->fold_count == 1);
    CHECK_EQ_U64(test, evplan_instance_at(&the_plan, WORK_VENUE, 0)->view.slots[0], CALENDAR_EVENT);
    CHECK_EQ_U64(test, evplan_instance_at(&the_plan, WORK_VENUE, 0)->view.base, 2 * EV_SCOPE_KINDS);
}

static void t_a_slot_folded_and_handled_emitting_more_is_refused(ctest_t *test) {
    const expect_report refused = {EVWIRE_SLOT, WORK_VENUE, WORK_STAFF, 0, CALENDAR_EVENT, 0};
    kit_app *kit = kit_clockwork();
    kit_module *shifts = kit_module_named(kit, "staff.shifts");
    evwire_report report;
    shifts->emits[0][1] = (ev_emit){.kind = STAFF_ROSTER, .most = 1, .entry = &staff_roster_entry};
    shifts->handlers[0].emit_count = 2;
    CHECK(test, folds_and_handles_one_slot(shifts));
    expect_found(test, &kit->application, &refused);
    expect_mode(test, &kit->application, EVWIRE_BENCH, &refused);
    CHECK_EQ_I64(test, build(&kit->application, &report), EVPLAN_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_SLOT);
}

CTEST_SUITE("evwire_wake_plan",
            {"the_cross_handler_gets_its_reference_and_bound", t_the_cross_handler_gets_its_reference_and_bound},
            {"the_cross_handler_gets_the_view_of_its_own_subsystem",
             t_the_cross_handler_gets_the_view_of_its_own_subsystem},
            {"a_slot_folded_and_handled_only_to_wake_is_accepted", t_a_slot_folded_and_handled_only_to_wake_is_accepted},
            {"a_slot_folded_and_handled_emitting_more_is_refused", t_a_slot_folded_and_handled_emitting_more_is_refused},
            {"the_plan_refuses_what_the_wiring_check_refuses", t_the_plan_refuses_what_the_wiring_check_refuses})
