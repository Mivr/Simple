#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/clockwork.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

static const evwire_place SHIFTS = {.system = WORK_VENUE, .subsystem = WORK_STAFF, .instance = 0};
static const expect_report REFUSED = {EVWIRE_SLOT, WORK_VENUE, WORK_STAFF, 0, CALENDAR_EVENT, 0};

static kit_module *shifts_of(kit_app *kit) {
    return kit_module_named(kit, "staff.shifts");
}

static void emits_one(kit_module *shifts, uint16_t kind, const ev_entry *entry) {
    shifts->emits[0][0] = (ev_emit){.kind = kind, .most = 1, .entry = entry};
    shifts->handlers[0].emit_count = 1;
}

static void emits_two(kit_module *shifts, ev_emit first, ev_emit second) {
    shifts->emits[0][0] = first;
    shifts->emits[0][1] = second;
    shifts->handlers[0].emit_count = 2;
}

static void refused(ctest_t *test, kit_app *kit) {
    expect_found(test, &kit->application, &REFUSED);
    expect_mode(test, &kit->application, EVWIRE_BENCH, &REFUSED);
}

static void handles_started(kit_module *shifts, ev_emit emitted) {
    shifts->emits[1][0] = emitted;
    shifts->handlers[1] = (ev_handler){.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
                                       .entry = &ev_rt_started_entry, .handle = fix_handle,
                                       .emits = shifts->emits[1], .emit_count = 1};
    shifts->module.handler_count = 2;
}

static void t_cross_handler_emitting_only_its_wake_is_accepted(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &SHIFTS, 0), CALENDAR_EVENT);
    CHECK_EQ_U64(test, shifts_of(kit)->module.handler_count, 1);
    CHECK_EQ_U64(test, shifts_of(kit)->emits[0][0].kind, STAFF_CLOCK_WAKE);
    handles_started(shifts_of(kit), (ev_emit){.kind = STAFF_ROSTER, .most = 1, .entry = &staff_roster_entry});
    expect_passes(test, &kit->application);
}

static void t_one_emitting_anything_else_is_slot_unresolved(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    emits_one(shifts, STAFF_ROSTER, &staff_roster_entry);
    refused(test, kit);
    emits_one(shifts, STAFF_CLOCK_TICK, &work_tick_entry);
    refused(test, kit);
    shifts->handlers[0].emit_count = 0;
    refused(test, kit);
    emits_one(shifts, STAFF_CLOCK_WAKE, &work_wake_entry);
    expect_passes(test, &kit->application);
}

static void t_one_emitting_the_wake_of_another_subsystem_is_refused(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    emits_one(shifts, CALENDAR_CLOCK_WAKE, &work_wake_entry);
    refused(test, kit);
    emits_one(shifts, WORK_SLOT_WAKE, &work_wake_entry);
    kit_binds(kit, &SHIFTS)[1] = (ev_bind){.slot = 1, .kind = CALENDAR_CLOCK_WAKE};
    kit_instance(kit, &SHIFTS)->bind_count = 2;
    refused(test, kit);
    kit_instance(kit, &SHIFTS)->bind_count = 1;
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &SHIFTS, 1), STAFF_CLOCK_WAKE);
}

static void t_one_emitting_its_wake_and_another_kind_is_refused(ctest_t *test) {
    const ev_emit wake = {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &work_wake_entry};
    const ev_emit roster = {.kind = STAFF_ROSTER, .most = 1, .entry = &staff_roster_entry};
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    emits_two(shifts, wake, roster);
    refused(test, kit);
    emits_two(shifts, roster, wake);
    refused(test, kit);
    emits_one(shifts, STAFF_CLOCK_WAKE, &work_wake_entry);
    expect_passes(test, &kit->application);
}

static void handles_letters(kit_module *shifts) {
    shifts->slots[0] = &post_letter_entry;
    shifts->handlers[0].entry = &post_letter_entry;
    shifts->folds[0][0].entry = &post_letter_entry;
}

static void t_a_handler_across_systems_is_still_refused(ctest_t *test) {
    const expect_report across = {EVWIRE_SLOT, WORK_VENUE, WORK_STAFF, 0, POST_LETTER, 0};
    kit_app *kit = kit_clockwork();
    handles_letters(shifts_of(kit));
    kit_binds(kit, &SHIFTS)[0] = (ev_bind){.slot = 0, .kind = POST_LETTER};
    expect_found(test, &kit->application, &across);
    expect_mode(test, &kit->application, EVWIRE_BENCH, &across);
    CHECK(test, evwire_kind_entry(&kit->application, WORK_OUTPOST, POST_LETTER) == &post_letter_entry);
    CHECK(test, evwire_kind_entry(&kit->application, WORK_VENUE, POST_LETTER) == NULL);
}

static void t_a_fold_only_bind_is_accepted_as_before(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    shifts->module.handler_count = 0;
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &SHIFTS, 0), CALENDAR_EVENT);
    shifts->folds[0][0] = shifts->folds[0][1];
    shifts->selectors[0].fold_count = 1;
    refused(test, kit);
}

static void t_an_absolute_cross_subsystem_handler_passes_as_before(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    shifts->handlers[0].kind = CALENDAR_EVENT;
    emits_one(shifts, STAFF_ROSTER, &staff_roster_entry);
    expect_passes(test, &kit->application);
    shifts->folds[0][0] = shifts->folds[0][1];
    shifts->selectors[0].fold_count = 1;
    refused(test, kit);
}

static void t_a_wake_through_its_named_slot_is_accepted(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    emits_one(shifts_of(kit), WORK_SLOT_WAKE, &work_wake_entry);
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &SHIFTS, 1), STAFF_CLOCK_WAKE);
}

static void t_a_wake_handled_slot_that_is_also_emitted_is_refused(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    handles_started(shifts, (ev_emit){.kind = WORK_SLOT_EVENT, .most = 1, .entry = &calendar_event_entry});
    refused(test, kit);
    shifts->emits[1][0] = (ev_emit){.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &work_wake_entry};
    expect_passes(test, &kit->application);
}

static void becomes_a_subsystem_named_clock(kit_app *kit, kit_module *shifts) {
    kit_subsystem(kit, WORK_VENUE, WORK_CALENDAR)->catalog = &calendar_plain_catalog;
    kit_subsystem(kit, WORK_VENUE, WORK_STAFF)->name = "clock";
    kit_subsystem(kit, WORK_VENUE, WORK_STAFF)->catalog = &lookalike_catalog;
    kit_system(kit, WORK_VENUE)->outlet_count = 0;
    shifts->module.name = "clock.shifts";
    shifts->selectors[0].name = "clock.shifts";
    shifts->module.slot_count = 1;
    shifts->folds[0][1] = (ev_fold){.kind = LOOKALIKE_CLOCK_WAKE, .least = sizeof(work_wake),
                                    .entry = &lookalike_wake_entry, .fold = fix_fold};
}

static void t_a_look_alike_wake_outside_a_library_is_refused(ctest_t *test) {
    kit_app *kit = kit_clockwork();
    kit_module *shifts = shifts_of(kit);
    becomes_a_subsystem_named_clock(kit, shifts);
    emits_one(shifts, LOOKALIKE_CLOCK_WAKE, &lookalike_wake_entry);
    refused(test, kit);
    shifts->module.handler_count = 0;
    expect_passes(test, &kit->application);
}

CTEST_SUITE("evwire_wake",
            {"a_cross_subsystem_handler_emitting_only_its_wake_is_accepted",
             t_cross_handler_emitting_only_its_wake_is_accepted},
            {"one_emitting_anything_else_is_slot_unresolved", t_one_emitting_anything_else_is_slot_unresolved},
            {"one_emitting_the_wake_of_another_subsystem_is_refused",
             t_one_emitting_the_wake_of_another_subsystem_is_refused},
            {"one_emitting_its_wake_and_another_kind_is_refused", t_one_emitting_its_wake_and_another_kind_is_refused},
            {"a_handler_across_systems_is_still_refused", t_a_handler_across_systems_is_still_refused},
            {"a_fold_only_bind_is_accepted_as_before", t_a_fold_only_bind_is_accepted_as_before},
            {"an_absolute_cross_subsystem_handler_passes_as_before",
             t_an_absolute_cross_subsystem_handler_passes_as_before},
            {"a_wake_through_its_named_slot_is_accepted",t_a_wake_through_its_named_slot_is_accepted},
            {"a_wake_handled_slot_that_is_also_emitted_is_refused",
             t_a_wake_handled_slot_that_is_also_emitted_is_refused},
            {"a_look_alike_wake_outside_a_library_is_refused", t_a_look_alike_wake_outside_a_library_is_refused})
