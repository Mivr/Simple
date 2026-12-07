#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

static shifts_shift shown[SHIFTS_PER_EVENT];
static shifts_event found[8];
static shifts_person_shift mine[4];

static bool scene_with_future_event(void) {
    return shifts_bench_scene() && bench_event(3, shifts_bench_start(3), shifts_bench_start(3) + 6 * BENCH_HOUR) && bench_link(3, 3) &&
           bench_commit_calendar();
}

static bool set_lines(shifts_line first, shifts_line second, unsigned count) {
    shifts_line lines[2] = {first, second};
    return bench_defaults(3, lines, count, BENCH_NOW + 1);
}

static bool fold_overlay(unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    staff_shift_row row = bench_row_fact(event, (shifts_place){position, slot}, 0, person);
    row.start_offset = -60;
    row.end_offset = 60;
    return bench_fold_row(&row);
}

static size_t mine_of(const shifts_query *query, size_t cap) {
    shifts_reader reader = shifts_bench_reader();
    return shifts_of_person(&reader, query, cap == 0 ? NULL : mine, cap);
}

static void t_a_started_event_keeps_its_shifts_when_the_defaults_change(ctest_t *test) {
    CHECK(test, scene_with_future_event());
    CHECK(test, fold_overlay(1, BENCH_BARMAN, 1, BENCH_ALEX));
    CHECK_EQ_I64(test, shifts_bench_tick(shifts_bench_start(1) + 60), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, set_lines((shifts_line){BENCH_DOOR, 1, 0, 0}, (shifts_line){0}, 1));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 1010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shown[0].person, BENCH_ALEX);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[2]), 2010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 3010 + SHIFTS_FROM_DEFAULTS);
}

static void t_a_planned_event_keeps_its_people_as_overlay_and_then_as_kept(ctest_t *test) {
    CHECK(test, scene_with_future_event());
    CHECK(test, fold_overlay(3, BENCH_BARMAN, 2, BENCH_SAM));
    CHECK(test, set_lines((shifts_line){BENCH_BARMAN, 3, -90, 0}, (shifts_line){BENCH_HOST, 1, 0, 0}, 1));
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[1]), 1020 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shown[1].person, BENCH_SAM);
    CHECK_EQ_I64(test, shown[1].start_offset, -90);
    CHECK(test, set_lines((shifts_line){BENCH_HOST, 1, 0, 0}, (shifts_line){0}, 1));
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 1020 + SHIFTS_KEPT);
    CHECK_EQ_U64(test, shown[0].person, BENCH_SAM);
    CHECK_EQ_I64(test, shown[0].start_offset, -60);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[1]), 2010 + SHIFTS_FROM_DEFAULTS);
}

static void t_a_leftover_overlay_and_a_stale_tombstone_are_hidden(ctest_t *test) {
    CHECK(test, scene_with_future_event());
    CHECK(test, bench_row(3, (shifts_place){BENCH_BARMAN, 1}, 0, 0));
    CHECK(test, bench_note(3, BENCH_BARMAN, 1, "spare apron"));
    CHECK(test, bench_row(3, (shifts_place){BENCH_BARMAN, 2}, STAFF_ROW_REMOVED, 0));
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 2);
    CHECK(test, set_lines((shifts_line){BENCH_HOST, 1, 0, 0}, (shifts_line){0}, 1));
    CHECK_EQ_U64(test, shifts_bench_entry(3)->n_rows, 2);
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 2010 + SHIFTS_FROM_DEFAULTS);
    CHECK(test, set_lines((shifts_line){BENCH_BARMAN, 2, 0, 0}, (shifts_line){0}, 1));
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 1010 + SHIFTS_FROM_DEFAULTS);
}

static void t_a_new_position_pay_reaches_planned_events_not_started_ones(ctest_t *test) {
    staff_shift_row fixed = bench_row_fact(3, (shifts_place){BENCH_BARMAN, 2}, STAFF_ROW_PAY_FIXED, BENCH_KIM);
    CHECK(test, scene_with_future_event());
    fixed.pay_cents = 5000;
    CHECK(test, bench_fold_row(&fixed));
    CHECK_EQ_I64(test, shifts_bench_tick(shifts_bench_start(1) + 60), EVTEST_OK);
    CHECK(test, bench_position(BENCH_BARMAN, "barman", 8000));
    CHECK(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT) == 3);
    CHECK(test, shown[0].pay_cents == 7000);
    CHECK(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT) == 3);
    CHECK(test, shown[0].pay_cents == 8000);
    CHECK_EQ_I64(test, shown[1].pay_cents, 5000);
}

static void t_an_event_without_series_shows_its_rows_only(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK_EQ_U64(test, shifts_bench_view(2, shown, SHIFTS_PER_EVENT), 0);
    CHECK(test, bench_series(8));
    CHECK(test, bench_link(2, 8));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_bench_view(2, shown, SHIFTS_PER_EVENT), 0);
    CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, 2}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_row(2, (shifts_place){BENCH_HOST, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_drop_row(2, BENCH_DOOR, 1));
    CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, 3}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, shifts_bench_view(2, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 2010 + SHIFTS_ADDED);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[1]), 3020 + SHIFTS_ADDED);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[2]), 3030 + SHIFTS_ADDED);
}

static void t_an_overlap_elsewhere_is_found_for_a_person(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_event(4, shifts_bench_start(1) + BENCH_HOUR, shifts_bench_start(1) + 3 * BENCH_HOUR));
    CHECK(test, bench_commit_calendar());
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX));
    CHECK(test, bench_row(4, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, BENCH_ALEX));
    CHECK_EQ_U64(test, mine_of(&(shifts_query){BENCH_ALEX, INT64_MIN, INT64_MAX}, 4), 2);
    CHECK_EQ_U64(test, mine[0].event.identity[15], 1);
    CHECK_EQ_I64(test, mine[0].shift.start_utc, shifts_bench_start(1) - BENCH_HOUR);
    CHECK_EQ_U64(test, mine[1].event.identity[15], 4);
    CHECK_EQ_U64(test, mine[1].shift.position, BENCH_DOOR);
    CHECK_EQ_U64(test, mine_of(&(shifts_query){BENCH_ALEX, shifts_bench_start(1) + BENCH_HOUR, shifts_bench_start(1) + BENCH_HOUR + 1}, 0), 2);
    CHECK_EQ_U64(test, mine_of(&(shifts_query){BENCH_ALEX, shifts_bench_start(1) + 3 * BENCH_HOUR, shifts_bench_start(1) + 4 * BENCH_HOUR}, 4), 1);
    CHECK_EQ_U64(test, mine_of(&(shifts_query){BENCH_SAM, INT64_MIN, INT64_MAX}, 4), 0);
}

static void t_a_removed_event_becomes_an_orphan_and_comes_back(ctest_t *test) {
    shifts_reader reader = shifts_bench_reader();
    CHECK_EQ_U64(test, scene_with_future_event(), 1);
    CHECK_EQ_U64(test, fold_overlay(3, BENCH_BARMAN, 2, BENCH_SAM), 1);
    CHECK_EQ_U64(test, bench_row(3, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, BENCH_KIM), 1);
    CHECK_EQ_U64(test, bench_drop_event(3), 1);
    CHECK_EQ_U64(test, bench_commit_calendar(), 1);
    CHECK_EQ_U64(test, shifts_orphans(&reader, found, 8), 1);
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]) == 1020 + SHIFTS_KEPT, 1);
    CHECK_EQ_U64(test, shown[0].start_utc == 0, 1);
    CHECK_EQ_U64(test, shown[0].end_utc == 0, 1);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[1]), 3010 + SHIFTS_ADDED);
    CHECK_EQ_U64(test, mine_of(&(shifts_query){BENCH_SAM, INT64_MIN, INT64_MAX}, 4), 0);
    CHECK_EQ_U64(test, bench_event(3, shifts_bench_start(3), shifts_bench_start(3) + 6 * BENCH_HOUR), 1);
    CHECK_EQ_U64(test, bench_link(3, 3), 1);
    CHECK_EQ_U64(test, bench_commit_calendar(), 1);
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 4);
    CHECK_EQ_U64(test, bench_row(3, (shifts_place){BENCH_BARMAN, 2}, 0, BENCH_SAM), 1);
    CHECK_EQ_U64(test, shifts_orphans(&reader, found, 8), 0);
}

static void t_an_orphan_of_added_shifts_is_freed_by_its_last_remove(ctest_t *test) {
    shifts_reader reader = shifts_bench_reader();
    CHECK_EQ_U64(test, shifts_bench_scene(), 1);
    CHECK_EQ_U64(test, bench_row(2, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, BENCH_KIM), 1);
    CHECK_EQ_U64(test, bench_row(2, (shifts_place){BENCH_HOST, 1}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, bench_drop_event(2), 1);
    CHECK_EQ_U64(test, bench_commit_calendar(), 1);
    CHECK_EQ_U64(test, shifts_orphans(&reader, found, 8), 1);
    CHECK_EQ_U64(test, bench_row(2, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, bench_drop_row(2, BENCH_DOOR, 1), 1);
    CHECK_EQ_U64(test, bench_drop_row(2, BENCH_HOST, 1), 1);
    CHECK_EQ_U64(test, shifts_bench_entry(2) == NULL, 1);
    CHECK_EQ_U64(test, shifts_orphans(&reader, found, 8), 0);
    CHECK_EQ_U64(test, !bench_event_of(2, &found[0]), 1);
}

static void t_a_started_event_stays_listed_when_the_calendar_drops_it(ctest_t *test) {
    shifts_reader reader = shifts_bench_reader();
    venue_calendar_span span = {.from_utc = shifts_bench_start(1), .to_utc = shifts_bench_start(3)};
    CHECK(test, shifts_bench_scene());
    CHECK_EQ_I64(test, shifts_bench_tick(shifts_bench_start(1) + 60), EVTEST_OK);
    CHECK(test, bench_drop_event(1));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_events_between(&reader, &span, found, 8), 2);
    CHECK(test, found[0].state == SHIFTS_STATE_STARTED);
    CHECK(test, found[0].calendar == NULL);
    CHECK(test, found[0].start_utc == shifts_bench_start(1));
    CHECK_EQ_U64(test, shifts_orphans(&reader, found, 8), 0);
    CHECK(test, bench_row(1, (shifts_place){BENCH_HOST, 1}, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, BENCH_KIM));
    CHECK(test, bench_drop_row(1, BENCH_BARMAN, 2));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), 2);
}

static void t_a_series_change_follows_the_new_set_and_keeps_people(ctest_t *test) {
    shifts_line doors[1] = {{BENCH_DOOR, 2, -15, 0}};
    CHECK(test, scene_with_future_event());
    CHECK(test, bench_series(5));
    CHECK(test, bench_commit_calendar());
    CHECK(test, bench_defaults(5, doors, 1, BENCH_NOW));
    CHECK(test, fold_overlay(3, BENCH_BARMAN, 2, BENCH_SAM));
    CHECK(test, bench_link(3, 5));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_bench_view(3, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[0]), 1020 + SHIFTS_KEPT);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[1]), 3010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(test, shifts_bench_code(&shown[2]), 3020 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_I64(test, shown[2].start_utc, shifts_bench_start(3) - 15 * 60);
}

static void t_an_event_before_the_first_set_gets_no_defaults_and_no_freeze(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_event(6, BENCH_NOW - 2 * BENCH_DAY, BENCH_NOW - 2 * BENCH_DAY + BENCH_HOUR));
    CHECK(test, bench_link(6, 3));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_bench_view(6, shown, SHIFTS_PER_EVENT), 0);
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK(test, shifts_bench_entry(6) == NULL);
}

static void t_a_set_applies_from_the_second_it_was_set(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_event(5, BENCH_NOW, BENCH_NOW + BENCH_HOUR));
    CHECK(test, bench_event(6, BENCH_NOW - 1, BENCH_NOW + BENCH_HOUR));
    CHECK(test, bench_link(5, 3));
    CHECK(test, bench_link(6, 3));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_bench_view(5, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, shifts_bench_view(6, shown, SHIFTS_PER_EVENT), 0);
}

CTEST_SUITE("shifts_cases",
    {"a_started_event_keeps_its_shifts_when_the_defaults_change",
     t_a_started_event_keeps_its_shifts_when_the_defaults_change},
    {"a_planned_event_keeps_its_people_as_overlay_and_then_as_kept",
     t_a_planned_event_keeps_its_people_as_overlay_and_then_as_kept},
    {"a_leftover_overlay_and_a_stale_tombstone_are_hidden", t_a_leftover_overlay_and_a_stale_tombstone_are_hidden},
    {"a_new_position_pay_reaches_planned_events_not_started_ones",
     t_a_new_position_pay_reaches_planned_events_not_started_ones},
    {"an_event_without_series_shows_its_rows_only", t_an_event_without_series_shows_its_rows_only},
    {"an_overlap_elsewhere_is_found_for_a_person", t_an_overlap_elsewhere_is_found_for_a_person},
    {"a_removed_event_becomes_an_orphan_and_comes_back", t_a_removed_event_becomes_an_orphan_and_comes_back},
    {"an_orphan_of_added_shifts_is_freed_by_its_last_remove", t_an_orphan_of_added_shifts_is_freed_by_its_last_remove},
    {"a_started_event_stays_listed_when_the_calendar_drops_it",
     t_a_started_event_stays_listed_when_the_calendar_drops_it},
    {"a_series_change_follows_the_new_set_and_keeps_people", t_a_series_change_follows_the_new_set_and_keeps_people},
    {"a_set_applies_from_the_second_it_was_set", t_a_set_applies_from_the_second_it_was_set},
    {"an_event_before_the_first_set_gets_no_defaults_and_no_freeze",
     t_an_event_before_the_first_set_gets_no_defaults_and_no_freeze})
