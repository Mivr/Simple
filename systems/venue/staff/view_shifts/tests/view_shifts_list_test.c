#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_fri_open[] =
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
    "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
    "  security 1 | 21:45-05:00 | OPEN | no pay\n";

static const char k_lounge_empty[] =
    "2026-12-04 Fri 23:00-03:00 | Late Lounge | series none | event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\n"
    "  no shifts\n";

static const char k_sunday_empty[] =
    "2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n"
    "  no shifts\n";

static const char k_fri2_open[] =
    "2026-12-11 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\n"
    "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
    "  security 1 | 21:45-05:00 | OPEN | no pay\n";

static char expected[8192];

static const char *joined(const char *first, const char *second, const char *third, const char *fourth) {
    strcpy(expected, first);
    strcat(expected, second);
    strcat(expected, third);
    strcat(expected, fourth);
    return expected;
}

static staff_answered_shifts list_of(uint8_t target, const char *from, const char *last) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.target = target;
    if (from != NULL) answered.from_night = vb_day(from);
    if (last != NULL) answered.to_night = vb_day(last);
    return answered;
}

static void t_no_arguments_plan_tonight_and_the_next_six_nights(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_NONE, NULL, NULL);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", joined("3 events from 2026-12-01 to 2026-12-07, 4 shifts, 4 open.\n", k_fri_open,
                                               k_lounge_empty, k_sunday_empty)));
}

static void t_a_range_plans_its_nights_with_open_slots(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_RANGE, "2026-12-05", "2026-12-11");
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", joined("2 events from 2026-12-05 to 2026-12-11, 4 shifts, 4 open.\n", k_sunday_empty,
                                               k_fri2_open, "")));
}

static void t_a_date_lists_every_event_of_that_night(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_NIGHT, "2026-12-04", "2026-12-04");
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", joined("2 events on 2026-12-04, 4 shifts, 4 open.\n", k_fri_open, k_lounge_empty, "")));
}

static void t_an_event_id_lists_that_event_only(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_EVENT, NULL, NULL);
    CHECK(test, vb_scene());
    vb_on_event(&answered, VB_FRI);
    CHECK(test, vb_says(&answered, "", joined("1 event, 4 shifts, 4 open.\n", k_fri_open, "", "")));
}

static void t_a_night_without_events_is_an_empty_list(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_NIGHT, "2026-12-02", "2026-12-02");
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "0 events on 2026-12-02, 0 shifts, 0 open.\n"));
}

static void t_the_default_week_starts_at_the_night_of_the_admission_time(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_NONE, NULL, NULL);
    CHECK(test, vb_scene());
    CHECK(test, vb_says_at(&answered, vb_local("2026-12-05", 15, 0),
                           joined("2 events from 2026-12-05 to 2026-12-11, 4 shifts, 4 open.\n", k_sunday_empty, k_fri2_open, "")));
    CHECK(test, vb_says_at(&answered, vb_local("2026-12-12", 15, 0), "0 events from 2026-12-12 to 2026-12-18, 0 shifts, 0 open.\n"));
}

static void t_a_range_of_one_night_is_titled_as_a_range(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_RANGE, "2026-12-06", "2026-12-06");
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", joined("1 event from 2026-12-06 to 2026-12-06, 0 shifts, 0 open.\n", k_sunday_empty, "", "")));
}

static void t_a_planned_shift_with_a_person_is_not_open(ctest_t *test) {
    staff_answered_shifts answered = list_of(STAFF_TARGET_EVENT, NULL, NULL);
    vb_row_spec row = {VB_FRI, VB_HOST, 1, 0, VB_KIM};
    CHECK(test, vb_scene());
    CHECK(test, vb_row(&row) && vb_publish());
    vb_on_event(&answered, VB_FRI);
    CHECK(test, vb_contains(&answered, "1 event, 4 shifts, 3 open.\n"));
    CHECK(test, vb_contains(&answered, "  host 1 | 21:30-05:00 | Kim Sample (#3) | EUR 65.00\n"));
}

CTEST_SUITE("view_shifts_list",
            {"no_arguments_plan_tonight_and_the_next_six_nights", t_no_arguments_plan_tonight_and_the_next_six_nights},
            {"a_range_plans_its_nights_with_open_slots", t_a_range_plans_its_nights_with_open_slots},
            {"a_date_lists_every_event_of_that_night", t_a_date_lists_every_event_of_that_night},
            {"an_event_id_lists_that_event_only", t_an_event_id_lists_that_event_only},
            {"a_night_without_events_is_an_empty_list", t_a_night_without_events_is_an_empty_list},
            {"the_default_week_starts_at_the_night_of_the_admission_time",
             t_the_default_week_starts_at_the_night_of_the_admission_time},
            {"a_range_of_one_night_is_titled_as_a_range", t_a_range_of_one_night_is_titled_as_a_range},
            {"a_planned_shift_with_a_person_is_not_open", t_a_planned_shift_with_a_person_is_not_open})
