#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_sun_header[] =
    "2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n";

static const char k_fri_header[] =
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n";

static char expected[4096];

static const char *joined(const char *first, const char *second, const char *third) {
    strcpy(expected, first);
    strcat(expected, second);
    strcat(expected, third);
    return expected;
}

static staff_answered_shifts added(const char *event, uint8_t position, uint8_t slot, uint32_t person) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ADD_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_on_event(&answered, event);
    vb_on_shift(&answered, position, slot, person);
    return answered;
}

static staff_answered_shifts removed(uint8_t position, uint8_t slot) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_REMOVE_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, position, slot, 0);
    return answered;
}

static void t_an_event_without_series_is_built_by_hand(ctest_t *test) {
    staff_answered_shifts door = added(VB_SUN, VB_DOOR, 1, 0);
    staff_answered_shifts barman = added(VB_SUN, VB_BARMAN, 1, VB_ALEX);
    vb_row_spec door_row = {VB_SUN, VB_DOOR, 1, STAFF_ROW_ADDED, 0};
    vb_row_spec barman_row = {VB_SUN, VB_BARMAN, 1, STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, VB_ALEX};
    barman.note_outcome = STAFF_NOTE_SET;
    CHECK(test, vb_scene() && vb_row(&door_row) && vb_publish());
    CHECK(test, vb_says(&door, "", joined("Added door 1.\n", k_sun_header, "  door 1 | 18:00-22:00 | OPEN | EUR 60.00 | added\n")));
    CHECK(test, vb_row_timed(&barman_row, -30, 30, SHIFTS_NO_PAY) && vb_note(VB_SUN, VB_BARMAN, 1, "keys at the bar"));
    CHECK(test, vb_publish());
    CHECK(test, vb_says(&barman, "",
                        joined("Added barman 1.\nNote set.\n", k_sun_header,
                               "  barman 1 | 17:30-22:30 | Alex Example (#1) | EUR 70.00 | note: keys at the bar | added\n"
                               "  door 1 | 18:00-22:00 | OPEN | EUR 60.00 | added\n")));
}

static void t_a_default_shift_removed_by_hand_leaves_the_block(ctest_t *test) {
    staff_answered_shifts host = removed(VB_HOST, 1);
    vb_row_spec dropped = {VB_FRI, VB_HOST, 1, STAFF_ROW_REMOVED, 0};
    CHECK(test, vb_scene() && vb_row(&dropped) && vb_publish());
    CHECK(test, vb_says(&host, "", joined("Removed host 1.\n", k_fri_header,
                                           "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                                           "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                                           "  security 1 | 21:45-05:00 | OPEN | no pay\n")));
}

static void t_an_added_and_a_removed_shift_on_one_event(ctest_t *test) {
    staff_answered_shifts third = added(VB_FRI, VB_BARMAN, 3, 0);
    staff_answered_shifts gone = removed(VB_BARMAN, 3);
    vb_row_spec row = {VB_FRI, VB_BARMAN, 3, STAFF_ROW_ADDED, 0};
    CHECK(test, vb_scene() && vb_row_timed(&row, -60, 60, SHIFTS_NO_PAY) && vb_publish());
    CHECK(test, vb_says(&third, "", joined("Added barman 3.\n", k_fri_header,
                                            "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                                            "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                                            "  barman 3 | 21:00-06:00 | OPEN | EUR 70.00 | added\n"
                                            "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                                            "  security 1 | 21:45-05:00 | OPEN | no pay\n")));
    CHECK(test, vb_drop_row(VB_FRI, VB_BARMAN, 3) && vb_publish());
    CHECK(test, vb_says(&gone, "", joined("Removed barman 3.\n", k_fri_header,
                                           "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                                           "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                                           "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                                           "  security 1 | 21:45-05:00 | OPEN | no pay\n")));
}

static void t_a_shift_with_a_person_is_not_removed(ctest_t *test) {
    staff_answered_shifts taken = removed(VB_HOST, 1);
    staff_answered_shifts none = removed(VB_HOST, 4);
    taken.outcome = none.outcome = STAFF_OUTCOME_REFUSED;
    taken.reason = STAFF_SHIFT_REASON_TAKEN;
    taken.person = VB_KIM;
    none.reason = STAFF_SHIFT_REASON_NO_SHIFT;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&taken, "", "Refused: Kim Sample (#3) is on host 1; unassign it first.\n"));
    CHECK(test, vb_says(&none, "", "Refused: this event has no host 4.\n"));
}

static void t_an_event_holds_sixteen_shifts(ctest_t *test) {
    staff_answered_shifts answered = added(VB_FRI, VB_DOOR, 0, 0);
    answered.outcome = STAFF_OUTCOME_REFUSED;
    answered.reason = STAFF_SHIFT_REASON_FULL_EVENT;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: this event has 16 shifts already.\n"));
}

static void t_add_takes_the_times_of_the_position_in_the_defaults(ctest_t *test) {
    staff_answered_shifts host = added(VB_FRI, VB_HOST, 2, 0);
    staff_answered_shifts dj_answer = added(VB_FRI, VB_DJ, 1, 0);
    vb_row_spec host_row = {VB_FRI, VB_HOST, 2, STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, 0};
    vb_row_spec dj_row = {VB_FRI, VB_DJ, 1, STAFF_ROW_ADDED, 0};
    CHECK(test, vb_scene() && vb_row_timed(&host_row, -30, 60, SHIFTS_NO_PAY) && vb_row(&dj_row) && vb_publish());
    CHECK(test, vb_contains(&host, "  host 2 | 21:30-06:00 | OPEN | EUR 65.00 | added\n"));
    CHECK(test, vb_contains(&dj_answer, "  dj 1 | 22:00-05:00 | OPEN | EUR 90.00 | added\n"));
}

static void t_an_added_shift_with_a_person_reports_the_overlaps(ctest_t *test) {
    staff_answered_shifts answered = added(VB_LOUNGE, VB_DOOR, 1, VB_SAM);
    vb_row_spec lounge = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec host = {VB_FRI, VB_HOST, 1, 0, VB_SAM};
    CHECK(test, vb_scene() && vb_row(&lounge) && vb_row(&host) && vb_publish());
    CHECK(test, vb_contains(&answered, "Overlap: Sam Sample (#2) is also on host 1 21:30-05:00 at Velvet Friday on 2026-12-04 (event "));
}

CTEST_SUITE("view_shifts_add",
            {"an_event_without_series_is_built_by_hand", t_an_event_without_series_is_built_by_hand},
            {"an_added_and_a_removed_shift_on_one_event", t_an_added_and_a_removed_shift_on_one_event},
            {"a_default_shift_removed_by_hand_leaves_the_block", t_a_default_shift_removed_by_hand_leaves_the_block},
            {"a_shift_with_a_person_is_not_removed", t_a_shift_with_a_person_is_not_removed},
            {"an_event_holds_sixteen_shifts", t_an_event_holds_sixteen_shifts},
            {"add_takes_the_times_of_the_position_in_the_defaults", t_add_takes_the_times_of_the_position_in_the_defaults},
            {"an_added_shift_with_a_person_reports_the_overlaps", t_an_added_shift_with_a_person_reports_the_overlaps})
