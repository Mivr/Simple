#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_alex_lines[] =
    "2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 70.00\n"
    "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | EUR 70.00\n";

static const char k_sam_lines[] =
    "2026-12-04 Fri 21:30-05:00 | host 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 65.00 | "
    "note: guest list | overlaps\n"
    "2026-12-04 Fri 23:00-03:00 | door 1 | Late Lounge | event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 | EUR 60.00 | "
    "overlaps\n";

static char expected[4096];

static const char *joined(const char *first, const char *second) {
    strcpy(expected, first);
    strcat(expected, second);
    return expected;
}

static bool crew(void) {
    vb_row_spec alex_one = {VB_FRI, VB_BARMAN, 1, 0, VB_ALEX};
    vb_row_spec alex_two = {VB_FRI2, VB_BARMAN, 1, 0, VB_ALEX};
    vb_row_spec sam_host = {VB_FRI, VB_HOST, 1, 0, VB_SAM};
    vb_row_spec sam_door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    return vb_scene() && vb_row(&alex_one) && vb_row(&alex_two) && vb_row(&sam_host) &&
           vb_note(VB_FRI, VB_HOST, 1, "guest list") && vb_row(&sam_door) && vb_publish();
}

static staff_answered_shifts mine_of(uint32_t caller) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    answered.call.ticket.person = caller;
    return answered;
}

static staff_answered_shifts list_person(uint32_t person, uint8_t target) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.person = person;
    answered.target = target;
    return answered;
}

static void t_my_shifts_answers_each_caller_with_their_own(ctest_t *test) {
    staff_answered_shifts alex = mine_of(VB_ALEX);
    staff_answered_shifts sam = mine_of(VB_SAM);
    staff_answered_shifts kim = mine_of(VB_KIM);
    CHECK(test, crew());
    CHECK(test, vb_says(&alex, "", joined("2 upcoming shifts for Alex Example (#1).\n", k_alex_lines)));
    CHECK(test, vb_says(&sam, "", joined("2 upcoming shifts for Sam Sample (#2).\n", k_sam_lines)));
    CHECK(test, vb_says(&kim, "", "0 upcoming shifts for Kim Sample (#3).\n"));
}

static void t_my_shifts_needs_a_person(ctest_t *test) {
    staff_answered_shifts answered = mine_of(0);
    bool is_error = false;
    CHECK(test, crew());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_STR(test, vb_text(&is_error), "the staff data is not available\n");
    CHECK(test, is_error);
}

static void t_past_shifts_are_not_upcoming(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_ALEX);
    CHECK(test, crew());
    CHECK(test, vb_says_at(&answered, vb_local("2026-12-05", 6, 0),
                           "1 upcoming shift for Alex Example (#1).\n"
                           "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                           "EUR 70.00\n"));
}

static void t_list_shifts_by_person_alone_by_night_and_by_range(ctest_t *test) {
    staff_answered_shifts alone = list_person(VB_SAM, STAFF_TARGET_NONE);
    staff_answered_shifts night = list_person(VB_SAM, STAFF_TARGET_NIGHT);
    staff_answered_shifts empty = list_person(VB_SAM, STAFF_TARGET_RANGE);
    staff_answered_shifts one = list_person(VB_ALEX, STAFF_TARGET_RANGE);
    night.from_night = night.to_night = vb_day("2026-12-04");
    empty.from_night = one.from_night = vb_day("2026-12-05");
    empty.to_night = one.to_night = vb_day("2026-12-11");
    CHECK(test, crew());
    CHECK(test, vb_says(&alone, "", joined("2 upcoming shifts of Sam Sample (#2).\n", k_sam_lines)));
    CHECK(test, vb_says(&night, "", joined("2 shifts of Sam Sample (#2) on 2026-12-04.\n", k_sam_lines)));
    CHECK(test, vb_says(&empty, "", "0 shifts of Sam Sample (#2) from 2026-12-05 to 2026-12-11.\n"));
    CHECK(test, vb_says(&one, "",
                        "1 shift of Alex Example (#1) from 2026-12-05 to 2026-12-11.\n"
                        "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                        "EUR 70.00\n"));
}

static void t_shifts_on_events_gone_from_the_calendar_come_last(ctest_t *test) {
    staff_answered_shifts mine = mine_of(VB_ALEX);
    staff_answered_shifts listed = list_person(VB_ALEX, STAFF_TARGET_NONE);
    const char *orphan =
        "1 more on events no longer in the calendar:\n"
        "(no date) | barman 1 | (removed from the calendar) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | EUR 70.00\n";
    listed.offset = 1;
    CHECK(test, crew() && vb_drop_event(VB_FRI2) && vb_publish());
    CHECK(test, vb_says(&mine, "",
                        joined("1 upcoming shift for Alex Example (#1).\n"
                               "2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event "
                               "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 70.00\n",
                               orphan)));
    CHECK(test, vb_says(&listed, "", joined("1 upcoming shift of Alex Example (#1).\n", orphan)));
}

static void t_an_offset_past_the_shifts_shows_only_the_title(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_ALEX);
    answered.offset = 5;
    CHECK(test, crew());
    CHECK(test, vb_says(&answered, "", "2 upcoming shifts for Alex Example (#1).\n"));
}

static void t_an_offset_skips_the_shifts_before_it(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_ALEX);
    answered.offset = 1;
    CHECK(test, crew());
    CHECK(test, vb_says(&answered, "",
                        "2 upcoming shifts for Alex Example (#1).\n"
                        "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                        "EUR 70.00\n"));
}

CTEST_SUITE("view_shifts_person",
            {"my_shifts_answers_each_caller_with_their_own", t_my_shifts_answers_each_caller_with_their_own},
            {"my_shifts_needs_a_person", t_my_shifts_needs_a_person},
            {"past_shifts_are_not_upcoming", t_past_shifts_are_not_upcoming},
            {"list_shifts_by_person_alone_by_night_and_by_range", t_list_shifts_by_person_alone_by_night_and_by_range},
            {"shifts_on_events_gone_from_the_calendar_come_last", t_shifts_on_events_gone_from_the_calendar_come_last},
            {"an_offset_past_the_shifts_shows_only_the_title", t_an_offset_past_the_shifts_shows_only_the_title},
            {"an_offset_skips_the_shifts_before_it", t_an_offset_skips_the_shifts_before_it})
