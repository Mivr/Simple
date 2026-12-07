#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"

enum { LATE_EVENT = 3 };

static shifts_shift shown[SHIFTS_PER_EVENT];

static bool scene_with_future_event(void) {
    return assign_bench_scene() && assign_bench_event(LATE_EVENT, assign_bench_start(3), assign_bench_start(3) + 6 * BENCH_HOUR) &&
           assign_bench_link(LATE_EVENT, 3) && assign_bench_commit_calendar();
}

static uint8_t refused_reason(evtest_rc result) {
    return result == EVTEST_OK ? assign_bench_reason() : 0xFE;
}

static void t_a_started_event_takes_assignments_on_its_frozen_rows(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_tick(assign_bench_start(1) + 60), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_EVENT_FROZEN);
    CHECK_EQ_U64(test, assign_bench_entry(1)->state, SHIFTS_ENTRY_FROZEN);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_HOST, 1, BENCH_KIM), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_outcome(1), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_row_at(0).flags, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED);
    CHECK_EQ_I64(test, bench_row_at(0).start_offset, -30);
    CHECK_EQ_I64(test, bench_row_at(0).pay_cents, 6500);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_HOST, 1), BENCH_KIM);
}

static void t_a_frozen_event_keeps_its_times_when_the_defaults_change(ctest_t *test) {
    shifts_line doors[1] = {{BENCH_DOOR, 1, 0, 0}};
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_tick(assign_bench_start(1) + 60), EVTEST_OK);
    CHECK(test, assign_bench_defaults(3, doors, 1, BENCH_NOW + 1));
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 2, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_I64(test, bench_row_at(0).start_offset, -60);
    CHECK_EQ_U64(test, bench_row_at(0).person, BENCH_SAM);
    CHECK_EQ_U64(test, refused_reason(bench_assign(1, BENCH_DOOR, 1, BENCH_KIM)), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_U64(test, assign_bench_view(1, shown, SHIFTS_PER_EVENT), 3);
}

static void t_remove_on_a_started_event_drops_the_row_without_a_tombstone(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_tick(assign_bench_start(1) + 60), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_remove(1, BENCH_BARMAN, 2), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(test, assign_bench_view(1, shown, SHIFTS_PER_EVENT), 2);
}

static void t_a_planned_event_keeps_its_people_as_overlay_and_then_as_kept(ctest_t *test) {
    shifts_line lines[2] = {{BENCH_BARMAN, 3, -90, 0}, {BENCH_HOST, 1, 0, 0}};
    CHECK(test, scene_with_future_event());
    CHECK_EQ_I64(test, bench_assign(LATE_EVENT, BENCH_BARMAN, 2, BENCH_SAM), EVTEST_OK);
    CHECK(test, assign_bench_defaults(3, lines, 1, BENCH_NOW + 1));
    CHECK_EQ_U64(test, assign_bench_view(LATE_EVENT, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, bench_code(&shown[1]), 1020 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_I64(test, shown[1].start_offset, -90);
    lines[0] = (shifts_line){BENCH_HOST, 1, 0, 0};
    CHECK(test, assign_bench_defaults(3, lines, 1, BENCH_NOW + 1));
    CHECK_EQ_U64(test, assign_bench_view(LATE_EVENT, shown, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(test, bench_code(&shown[0]), 1020 + SHIFTS_KEPT);
    CHECK_EQ_I64(test, bench_assign(LATE_EVENT, BENCH_BARMAN, 2, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_outcome(), STAFF_OUTCOME_UNCHANGED);
}

static void t_a_removed_event_becomes_an_orphan_and_comes_back(ctest_t *test) {
    CHECK(test, scene_with_future_event());
    CHECK_EQ_I64(test, bench_assign(LATE_EVENT, BENCH_BARMAN, 2, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_add(LATE_EVENT, BENCH_DOOR, BENCH_KIM), EVTEST_OK);
    CHECK(test, assign_bench_drop_event(LATE_EVENT) && assign_bench_commit_calendar());
    CHECK_EQ_U64(test, assign_bench_view(LATE_EVENT, shown, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(test, refused_reason(assign_bench_add(LATE_EVENT, BENCH_DOOR, 0)), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK_EQ_U64(test, refused_reason(bench_assign(LATE_EVENT, BENCH_DOOR, 1, BENCH_ALEX)), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK(test, assign_bench_event(LATE_EVENT, assign_bench_start(3), assign_bench_start(3) + 6 * BENCH_HOUR));
    CHECK(test, assign_bench_link(LATE_EVENT, 3) && assign_bench_commit_calendar());
    CHECK_EQ_U64(test, assign_bench_view(LATE_EVENT, shown, SHIFTS_PER_EVENT), 4);
    CHECK_EQ_U64(test, bench_person_on(LATE_EVENT, BENCH_BARMAN, 2), BENCH_SAM);
    CHECK(test, assign_bench_drop_event(LATE_EVENT) && assign_bench_commit_calendar());
    CHECK_EQ_I64(test, bench_unassign(LATE_EVENT, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_remove(LATE_EVENT, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_U64(test, refused_reason(assign_bench_remove(LATE_EVENT, BENCH_BARMAN, 2)), STAFF_SHIFT_REASON_TAKEN);
}

static void t_an_orphan_of_added_shifts_is_freed_by_its_last_remove(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_add(2, BENCH_DOOR, BENCH_KIM), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_add(2, BENCH_HOST, 0), EVTEST_OK);
    CHECK(test, assign_bench_drop_event(2) && assign_bench_commit_calendar());
    CHECK_EQ_I64(test, bench_unassign(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_remove(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_remove(2, BENCH_HOST, 1), EVTEST_OK);
    CHECK(test, assign_bench_entry(2) == NULL);
    CHECK_EQ_U64(test, assign_bench_view(2, shown, SHIFTS_PER_EVENT), 0);
}

static void t_a_started_event_stays_assignable_when_the_calendar_drops_it(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_tick(assign_bench_start(1) + 60), EVTEST_OK);
    CHECK(test, assign_bench_drop_event(1) && assign_bench_commit_calendar());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_HOST, 1, BENCH_KIM), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_reason(), 0);
    CHECK_EQ_U64(test, assign_bench_outcome(), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_I64(test, assign_bench_remove(1, BENCH_BARMAN, 2), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(test, assign_bench_view(1, shown, SHIFTS_PER_EVENT), 2);
}

static void t_a_series_change_follows_the_new_set_and_keeps_people(ctest_t *test) {
    shifts_line doors[1] = {{BENCH_DOOR, 2, -15, 0}};
    CHECK(test, scene_with_future_event());
    CHECK(test, assign_bench_series(5) && assign_bench_defaults(5, doors, 1, BENCH_NOW));
    CHECK_EQ_I64(test, bench_assign(LATE_EVENT, BENCH_BARMAN, 2, BENCH_SAM), EVTEST_OK);
    CHECK(test, assign_bench_link(LATE_EVENT, 5) && assign_bench_commit_calendar());
    CHECK_EQ_U64(test, assign_bench_view(LATE_EVENT, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, bench_code(&shown[0]), 1020 + SHIFTS_KEPT);
    CHECK_EQ_I64(test, bench_assign(LATE_EVENT, BENCH_DOOR, 2, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_I64(test, bench_row_at(0).start_offset, -15);
}

static void t_an_event_before_the_first_set_has_no_defaults_but_takes_rows(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK(test, assign_bench_event(6, BENCH_NOW - 2 * BENCH_DAY, BENCH_NOW - 2 * BENCH_DAY + BENCH_HOUR));
    CHECK(test, assign_bench_link(6, 3) && assign_bench_commit_calendar());
    CHECK_EQ_U64(test, assign_bench_view(6, shown, SHIFTS_PER_EVENT), 0);
    CHECK_EQ_U64(test, refused_reason(bench_assign(6, BENCH_BARMAN, 1, BENCH_ALEX)), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_I64(test, assign_bench_add(6, BENCH_DOOR, 0), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_view(6, shown, SHIFTS_PER_EVENT), 1);
}

static void t_one_person_is_refused_twice_on_one_event_not_on_two(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, refused_reason(bench_assign(1, BENCH_HOST, 1, BENCH_ALEX)), STAFF_SHIFT_REASON_TWICE);
    CHECK_EQ_I64(test, assign_bench_add(2, BENCH_DOOR, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_reason(), 0);
}

CTEST_SUITE("assign_cases",
    {"a_started_event_takes_assignments_on_its_frozen_rows", t_a_started_event_takes_assignments_on_its_frozen_rows},
    {"a_frozen_event_keeps_its_times_when_the_defaults_change", t_a_frozen_event_keeps_its_times_when_the_defaults_change},
    {"remove_on_a_started_event_drops_the_row_without_a_tombstone",
     t_remove_on_a_started_event_drops_the_row_without_a_tombstone},
    {"a_planned_event_keeps_its_people_as_overlay_and_then_as_kept",
     t_a_planned_event_keeps_its_people_as_overlay_and_then_as_kept},
    {"a_removed_event_becomes_an_orphan_and_comes_back", t_a_removed_event_becomes_an_orphan_and_comes_back},
    {"an_orphan_of_added_shifts_is_freed_by_its_last_remove", t_an_orphan_of_added_shifts_is_freed_by_its_last_remove},
    {"a_started_event_stays_assignable_when_the_calendar_drops_it",
     t_a_started_event_stays_assignable_when_the_calendar_drops_it},
    {"a_series_change_follows_the_new_set_and_keeps_people", t_a_series_change_follows_the_new_set_and_keeps_people},
    {"an_event_before_the_first_set_has_no_defaults_but_takes_rows",
     t_an_event_before_the_first_set_has_no_defaults_but_takes_rows},
    {"one_person_is_refused_twice_on_one_event_not_on_two",
     t_one_person_is_refused_twice_on_one_event_not_on_two})
