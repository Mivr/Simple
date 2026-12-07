#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

enum {
    STRAY_TAIL = 2u * EV_RECORD_EVENT_OVERHEAD + sizeof(probe_go) + sizeof(probe_first),
    WIDE_LIMIT = WIDE_STEP_BYTES - EV_STEP_REFUSAL_BYTES
};

static kit_walk walk;

static lab_kit *wide_stray(ctest_t *test, uint16_t stray, bool check_states, evstep_rc expected) {
    lab_kit *kit = evstep_kit_open(&evstep_wide_application, EVWIRE_STRICT);
    probe_go order = expect_order(GO_STRAY, stray);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    kit->engine.check_states = check_states;
    kit_go(kit, &order, NULL);
    CHECK_EQ_I64(test, kit_run(kit), expected);
    return kit;
}

static void refused(ctest_t *test, uint16_t stray, uint16_t module) {
    lab_kit *kit = wide_stray(test, stray, true, EVSTEP_REFUSED);
    ev_step_refused want = expect_want(EV_REFUSED_INVALID_EMIT, PROBE_GO, EV_NO_KIND);
    want.module = module;
    expect_refusal(test, kit, &want);
}

static void t_stray_places_are_where_the_cases_need_them(ctest_t *test) {
    CHECK(test, STRAY_TAIL + lab_stray_offset(STRAY_WINDOW_LAST) == STRAY_TAIL + LAB_GUARD_BYTES - 1u);
    CHECK(test, STRAY_TAIL + lab_stray_offset(STRAY_FAR_IN_BUDGET) < WIDE_LIMIT);
    CHECK(test, STRAY_TAIL + lab_stray_offset(STRAY_PAST_BUDGET) >= WIDE_STEP_BYTES);
    CHECK(test, STRAY_TAIL + lab_stray_offset(STRAY_PAST_BUDGET) < KIT_AREA_BYTES);
}

static void t_byte_just_past_the_reservation_is_refused_naming_the_instance(ctest_t *test) {
    refused(test, STRAY_JUST_PAST, ACT_INSTANCE);
}

static void t_byte_at_the_window_last_byte_is_refused_naming_the_instance(ctest_t *test) {
    refused(test, STRAY_WINDOW_LAST, ACT_INSTANCE);
}

static void t_byte_just_beyond_the_window_is_refused_naming_no_instance(ctest_t *test) {
    refused(test, STRAY_WINDOW_BEYOND, EV_NO_INSTANCE);
}

static void t_byte_far_past_inside_the_budget_is_refused_naming_no_instance(ctest_t *test) {
    refused(test, STRAY_FAR_IN_BUDGET, EV_NO_INSTANCE);
}

static void t_byte_past_the_budget_is_refused_naming_no_instance(ctest_t *test) {
    refused(test, STRAY_PAST_BUDGET, EV_NO_INSTANCE);
}

static void t_byte_inside_the_reservation_twin_runs(ctest_t *test) {
    lab_kit *kit = wide_stray(test, STRAY_NONE, true, EVSTEP_DONE);
    expect_done(test, kit, 5);
    CHECK(test, kit_plan_holds(kit));
}

static void t_stray_without_the_flag_completes_and_next_reserve_clears_it(ctest_t *test) {
    lab_kit *kit = wide_stray(test, STRAY_JUST_PAST, false, EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 5);
    CHECK_EQ_U64(test, walk.records[2].offset, STRAY_TAIL);
    CHECK(test, kit->area.bytes[STRAY_TAIL + STRAY_AFTER_RECORD] != STRAY_BYTE);
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit));
}

static void stays_outside_records(ctest_t *test, uint16_t stray) {
    lab_kit *kit = wide_stray(test, stray, false, EVSTEP_DONE);
    uint32_t place = STRAY_TAIL + lab_stray_offset(stray);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 5);
    CHECK(test, kit->area.used <= place);
    CHECK_EQ_U64(test, kit->area.bytes[place], STRAY_BYTE);
    CHECK(test, kit_zero_from(kit, place + 1u) && kit_guards_hold(kit));
}

static void t_far_stray_without_the_flag_stays_outside_records(ctest_t *test) {
    stays_outside_records(test, STRAY_FAR_IN_BUDGET);
}

static void t_stray_past_budget_without_the_flag_stays_outside_records(ctest_t *test) {
    stays_outside_records(test, STRAY_PAST_BUDGET);
}

CTEST_SUITE("evstep_window", {"stray_places_are_where_the_cases_need_them", t_stray_places_are_where_the_cases_need_them},
            {"byte_just_past_the_reservation_is_refused_naming_the_instance",
             t_byte_just_past_the_reservation_is_refused_naming_the_instance},
            {"byte_at_the_window_last_byte_is_refused_naming_the_instance",
             t_byte_at_the_window_last_byte_is_refused_naming_the_instance},
            {"byte_just_beyond_the_window_is_refused_naming_no_instance",
             t_byte_just_beyond_the_window_is_refused_naming_no_instance},
            {"byte_far_past_inside_the_budget_is_refused_naming_no_instance",
             t_byte_far_past_inside_the_budget_is_refused_naming_no_instance},
            {"byte_past_the_budget_is_refused_naming_no_instance", t_byte_past_the_budget_is_refused_naming_no_instance},
            {"byte_inside_the_reservation_twin_runs", t_byte_inside_the_reservation_twin_runs},
            {"stray_without_the_flag_completes_and_next_reserve_clears_it",
             t_stray_without_the_flag_completes_and_next_reserve_clears_it},
            {"far_stray_without_the_flag_stays_outside_records", t_far_stray_without_the_flag_stays_outside_records},
            {"stray_past_budget_without_the_flag_stays_outside_records",
             t_stray_past_budget_without_the_flag_stays_outside_records})
