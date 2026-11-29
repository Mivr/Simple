#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_shift_t g_v[SHIFTS_PER_EVENT];
static shifts_event_t g_e[8];
static shifts_person_shift_t g_mine[4];

static bool scene_with_future_event(void) {
    return sfx_scene(&g_w) && sfx_calendar_event(&g_w, 3, sfx_start(3), sfx_start(3) + 6 * SFX_HOUR) &&
           sfx_calendar_link(&g_w, 3, 3);
}

static unsigned set_lines(shifts_line_t a, shifts_line_t b, uint8_t n) {
    shifts_line_t l[2] = {a, b};
    return sfx_defaults(&g_w, 3, l, n, SFX_T0 + 1);
}

static uint32_t code(const shifts_shift_t *x) {
    return x->position * 1000u + x->slot * 10u + x->source;
}

static void t_a_started_event_keeps_its_shifts_when_the_defaults_change(ctest_t *t) {
    CHECK(t, scene_with_future_event());
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 60), 1);
    CHECK_EQ_U64(t, set_lines(sfx_line(SFX_DOOR, 1, 0, 0), sfx_line(SFX_DOOR, 1, 0, 0), 1), 2);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(t, code(&g_v[0]), 1010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(t, g_v[0].person, SFX_ALEX);
    CHECK_EQ_U64(t, code(&g_v[2]), 2010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_U64(t, code(&g_v[0]), 3010 + SHIFTS_FROM_DEFAULTS);
}

static void t_a_planned_event_keeps_its_people_as_overlay_and_then_as_kept(ctest_t *t) {
    CHECK(t, scene_with_future_event());
    CHECK_EQ_U64(t, sfx_assign(&g_w, 3, SFX_BARMAN, 2, SFX_SAM), 1);
    CHECK_EQ_U64(t, set_lines(sfx_line(SFX_BARMAN, 3, -90, 0), sfx_line(SFX_HOST, 1, 0, 0), 1), 2);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(t, code(&g_v[1]), 1020 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(t, g_v[1].person, SFX_SAM);
    CHECK_EQ_I64(t, g_v[1].start_offset, -90);
    CHECK_EQ_U64(t, set_lines(sfx_line(SFX_HOST, 1, 0, 0), sfx_line(SFX_HOST, 1, 0, 0), 1), 2);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(t, code(&g_v[0]), 1020 + SHIFTS_KEPT);
    CHECK_EQ_U64(t, g_v[0].person, SFX_SAM);
    CHECK_EQ_I64(t, g_v[0].start_offset, -60);
    CHECK_EQ_U64(t, code(&g_v[1]), 2010 + SHIFTS_FROM_DEFAULTS);
}

static void t_a_leftover_overlay_and_a_stale_tombstone_are_hidden(ctest_t *t) {
    shifts_note_t n = sfx_note(3, SFX_BARMAN, 1, "spare apron");
    CHECK(t, scene_with_future_event());
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n), 2);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 3, SFX_BARMAN, 2), 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(t, set_lines(sfx_line(SFX_HOST, 1, 0, 0), sfx_line(SFX_HOST, 1, 0, 0), 1), 2);
    CHECK_EQ_U64(t, sfx_entry(&g_w.staff, 3)->n_rows, 2);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_U64(t, code(&g_v[0]), 2010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(t, set_lines(sfx_line(SFX_BARMAN, 2, 0, 0), sfx_line(SFX_HOST, 1, 0, 0), 1), 2);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_U64(t, code(&g_v[0]), 1010 + SHIFTS_FROM_DEFAULTS);
}

static void t_a_new_position_pay_reaches_planned_events_not_started_ones(ctest_t *t) {
    shifts_position_t p = sfx_position(SFX_BARMAN, "barman", 8000);
    shifts_put_t fixed = sfx_put_pay(3, SFX_BARMAN, 2, SFX_KIM, 5000);
    CHECK(t, scene_with_future_event());
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_ASSIGN, &fixed, sizeof fixed), 1);
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 60), 1);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p), 1);
    CHECK(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT) == 3 && g_v[0].pay_cents == 7000);
    CHECK(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT) == 3 && g_v[0].pay_cents == 8000);
    CHECK_EQ_I64(t, g_v[1].pay_cents, 5000);
}

static void t_an_event_without_series_shows_its_rows_only(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_view(&g_w, 2, g_v, SHIFTS_PER_EVENT), 0);
    CHECK(t, sfx_calendar_series(&g_w, 8, "Bare Series") && sfx_calendar_link(&g_w, 2, 8));
    CHECK_EQ_U64(t, sfx_view(&g_w, 2, g_v, SHIFTS_PER_EVENT), 0);
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_DOOR, 0) + sfx_add(&g_w, 2, SFX_DOOR, 0) + sfx_add(&g_w, 2, SFX_HOST, 0), 3);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 2, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_DOOR, 0), 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 2, g_v, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(t, code(&g_v[0]), 2010 + SHIFTS_ADDED);
    CHECK_EQ_U64(t, code(&g_v[1]), 3020 + SHIFTS_ADDED);
    CHECK_EQ_U64(t, code(&g_v[2]), 3030 + SHIFTS_ADDED);
}

static void t_same_person_twice_is_refused_and_an_overlap_elsewhere_found(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_event(&g_w, 4, sfx_start(1) + SFX_HOUR, sfx_start(1) + 3 * SFX_HOUR));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_TWICE);
    CHECK_EQ_U64(t, sfx_add(&g_w, 4, SFX_DOOR, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), 0);
    CHECK_EQ_U64(t, shifts_of_person(&g_w.staff, &g_w.cal, SFX_ALEX, INT64_MIN, INT64_MAX, g_mine, 4), 2);
    CHECK_EQ_U64(t, g_mine[0].event.id[15], 1);
    CHECK_EQ_I64(t, g_mine[0].shift.start_utc, sfx_start(1) - SFX_HOUR);
    CHECK_EQ_U64(t, g_mine[1].event.id[15], 4);
    CHECK_EQ_U64(t, g_mine[1].shift.position, SFX_DOOR);
    CHECK_EQ_U64(t, shifts_of_person(&g_w.staff, &g_w.cal, SFX_ALEX, sfx_start(1) + SFX_HOUR,
                                     sfx_start(1) + SFX_HOUR + 1, NULL, 0), 2);
    CHECK_EQ_U64(t, shifts_of_person(&g_w.staff, &g_w.cal, SFX_ALEX, sfx_start(1) + 3 * SFX_HOUR,
                                     sfx_start(1) + 4 * SFX_HOUR, g_mine, 4), 1);
    CHECK_EQ_U64(t, shifts_of_person(&g_w.staff, &g_w.cal, SFX_SAM, INT64_MIN, INT64_MAX, g_mine, 4), 0);
}

static void t_a_removed_event_becomes_an_orphan_and_comes_back(ctest_t *t) {
    CHECK(t, scene_with_future_event());
    CHECK_EQ_U64(t, sfx_assign(&g_w, 3, SFX_BARMAN, 2, SFX_SAM) + sfx_add(&g_w, 3, SFX_DOOR, SFX_KIM), 2);
    CHECK(t, sfx_calendar_drop(&g_w, 3));
    CHECK_EQ_U64(t, shifts_orphans(&g_w.staff, &g_w.cal, g_e, 8), 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 2);
    CHECK(t, code(&g_v[0]) == 1020 + SHIFTS_KEPT && g_v[0].start_utc == 0 && g_v[0].end_utc == 0);
    CHECK_EQ_U64(t, code(&g_v[1]), 3010 + SHIFTS_ADDED);
    CHECK_EQ_U64(t, shifts_of_person(&g_w.staff, &g_w.cal, SFX_SAM, INT64_MIN, INT64_MAX, g_mine, 4), 0);
    CHECK_EQ_U64(t, sfx_add(&g_w, 3, SFX_DOOR, 0) == 1 && sfx_reason(&g_w) == SHIFTS_REJECT_NO_EVENT, 1);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 3, SFX_DOOR, 1, SFX_ALEX) == 1 && sfx_reason(&g_w) == SHIFTS_REJECT_NO_EVENT, 1);
    CHECK(t, sfx_calendar_event(&g_w, 3, sfx_start(3), sfx_start(3) + 6 * SFX_HOUR) && sfx_calendar_link(&g_w, 3, 3));
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 4);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 3, SFX_BARMAN, 2), SFX_SAM);
    CHECK(t, sfx_calendar_drop(&g_w, 3));
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 3, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 3, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 3, SFX_BARMAN, 2) == 1 && sfx_reason(&g_w) == SHIFTS_REJECT_TAKEN, 1);
    CHECK_EQ_U64(t, shifts_orphans(&g_w.staff, &g_w.cal, g_e, 8), 1);
}

static void t_an_orphan_of_added_shifts_is_freed_by_its_last_remove(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_DOOR, SFX_KIM) + sfx_add(&g_w, 2, SFX_HOST, 0), 2);
    CHECK(t, sfx_calendar_drop(&g_w, 2));
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 2, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 2, SFX_DOOR, 1) + sfx_remove(&g_w, 2, SFX_HOST, 1), 2);
    CHECK(t, sfx_entry(&g_w.staff, 2) == NULL);
    CHECK_EQ_U64(t, shifts_orphans(&g_w.staff, &g_w.cal, g_e, 8), 0);
    CHECK(t, !sfx_event(&g_w, 2, &g_e[0]));
}

static void t_a_started_event_stays_listed_when_the_calendar_drops_it(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 60), 1);
    CHECK(t, sfx_calendar_drop(&g_w, 1));
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(1), sfx_start(3), g_e, 8), 2);
    CHECK(t, g_e[0].state == SHIFTS_STATE_STARTED && g_e[0].cal == NULL && g_e[0].start_utc == sfx_start(1));
    CHECK_EQ_U64(t, shifts_orphans(&g_w.staff, &g_w.cal, g_e, 8), 0);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_KIM), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), 0);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 1, SFX_BARMAN, 2), 1);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 2);
}

static void t_a_series_change_follows_the_new_set_and_keeps_people(ctest_t *t) {
    shifts_line_t doors[1] = {sfx_line(SFX_DOOR, 2, -15, 0)};
    CHECK(t, scene_with_future_event());
    CHECK(t, sfx_calendar_series(&g_w, 5, "Late Lounge"));
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 5, doors, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 3, SFX_BARMAN, 2, SFX_SAM), 1);
    CHECK(t, sfx_calendar_link(&g_w, 3, 5));
    CHECK_EQ_U64(t, sfx_view(&g_w, 3, g_v, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(t, code(&g_v[0]), 1020 + SHIFTS_KEPT);
    CHECK_EQ_U64(t, code(&g_v[1]), 3010 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(t, code(&g_v[2]), 3020 + SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_I64(t, g_v[2].start_utc, sfx_start(3) - 15 * 60);
}

static void t_an_event_before_the_first_set_gets_no_defaults_and_no_freeze(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_event(&g_w, 6, SFX_T0 - 2 * SFX_DAY, SFX_T0 - 2 * SFX_DAY + SFX_HOUR));
    CHECK(t, sfx_calendar_link(&g_w, 6, 3));
    CHECK_EQ_U64(t, sfx_view(&g_w, 6, g_v, SHIFTS_PER_EVENT), 0);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 0);
    CHECK(t, sfx_entry(&g_w.staff, 6) == NULL);
    CHECK_EQ_U64(t, sfx_add(&g_w, 6, SFX_DOOR, 0), 1);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 6, g_v, SHIFTS_PER_EVENT), 1);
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
    {"same_person_twice_is_refused_and_an_overlap_elsewhere_found",
     t_same_person_twice_is_refused_and_an_overlap_elsewhere_found},
    {"a_removed_event_becomes_an_orphan_and_comes_back", t_a_removed_event_becomes_an_orphan_and_comes_back},
    {"an_orphan_of_added_shifts_is_freed_by_its_last_remove", t_an_orphan_of_added_shifts_is_freed_by_its_last_remove},
    {"a_started_event_stays_listed_when_the_calendar_drops_it",
     t_a_started_event_stays_listed_when_the_calendar_drops_it},
    {"a_series_change_follows_the_new_set_and_keeps_people", t_a_series_change_follows_the_new_set_and_keeps_people},
    {"an_event_before_the_first_set_gets_no_defaults_and_no_freeze",
     t_an_event_before_the_first_set_gets_no_defaults_and_no_freeze})
