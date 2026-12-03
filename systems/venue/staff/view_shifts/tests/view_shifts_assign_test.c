#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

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

static staff_answered_shifts assigned(uint8_t outcome, uint8_t position, uint8_t slot, uint32_t person) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, outcome);
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, position, slot, person);
    return answered;
}

static bool put(uint8_t position, uint8_t slot, uint32_t person) {
    vb_row_spec row = {VB_FRI, position, slot, 0, person};
    return vb_row(&row);
}

static void t_a_person_is_put_on_the_shift_named(ctest_t *test) {
    staff_answered_shifts answered = assigned(STAFF_OUTCOME_CHANGED, VB_BARMAN, 2, VB_SAM);
    CHECK(test, vb_scene() && put(VB_BARMAN, 2, VB_SAM) && vb_publish());
    CHECK(test, vb_says(&answered, "",
                        joined("Assigned Sam Sample (#2) to barman 2.\n", k_fri_header,
                               "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                               "  barman 2 | 21:00-06:00 | Sam Sample (#2) | EUR 70.00\n"
                               "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                               "  security 1 | 21:45-05:00 | OPEN | no pay\n")));
}

static void t_an_overlap_with_another_event_is_allowed_and_reported(ctest_t *test) {
    staff_answered_shifts answered = assigned(STAFF_OUTCOME_CHANGED, VB_HOST, 1, VB_SAM);
    vb_row_spec lounge = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    CHECK(test, vb_scene() && vb_row(&lounge) && put(VB_HOST, 1, VB_SAM) && vb_publish());
    CHECK(test, vb_says(&answered, "",
                        joined("Assigned Sam Sample (#2) to host 1.\n", k_fri_header,
                               "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                               "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                               "  host 1 | 21:30-05:00 | Sam Sample (#2) | EUR 65.00\n"
                               "  security 1 | 21:45-05:00 | OPEN | no pay\n"
                               "Overlap: Sam Sample (#2) is also on door 1 23:00-03:00 at Late Lounge on 2026-12-04 (event "
                               "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99).\n")));
}

static void t_the_same_assignment_again_is_unchanged(ctest_t *test) {
    staff_answered_shifts answered = assigned(STAFF_OUTCOME_UNCHANGED, VB_BARMAN, 1, VB_ALEX);
    CHECK(test, vb_scene() && put(VB_BARMAN, 1, VB_ALEX) && vb_publish());
    CHECK(test, vb_starts_with(&answered, "Unchanged: Alex Example (#1) is already on barman 1.\n2026-12-04 Fri"));
}

static void t_times_pay_and_note_change_this_shift_only(ctest_t *test) {
    staff_answered_shifts answered = assigned(STAFF_OUTCOME_CHANGED, VB_BARMAN, 1, VB_ALEX);
    vb_row_spec row = {VB_FRI, VB_BARMAN, 1, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, VB_ALEX};
    answered.note_outcome = STAFF_NOTE_SET;
    CHECK(test, vb_scene() && vb_row_timed(&row, -90, 90, 8000) && vb_note(VB_FRI, VB_BARMAN, 1, "brings the guest list"));
    CHECK(test, vb_publish());
    CHECK(test, vb_says(&answered, "",
                        joined("Assigned Alex Example (#1) to barman 1.\nNote set.\n", k_fri_header,
                               "  barman 1 | 20:30-06:30 | Alex Example (#1) | EUR 80.00 | note: brings the guest list\n"
                               "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                               "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                               "  security 1 | 21:45-05:00 | OPEN | no pay\n")));
}

static void t_a_cleared_note_and_a_pay_of_none_read_plainly(ctest_t *test) {
    staff_answered_shifts answered = assigned(STAFF_OUTCOME_UNCHANGED, VB_BARMAN, 2, VB_SAM);
    vb_row_spec row = {VB_FRI, VB_BARMAN, 2, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, VB_SAM};
    answered.note_outcome = STAFF_NOTE_CLEARED;
    CHECK(test, vb_scene() && vb_row_timed(&row, 360, 60, SHIFTS_NO_PAY) && vb_publish());
    CHECK(test, vb_starts_with(&answered, "Unchanged: Sam Sample (#2) is already on barman 2.\nNote cleared.\n"));
    CHECK(test, vb_contains(&answered, "  barman 2 | 04:00-06:00 | Sam Sample (#2) | no pay\n"));
}

static void t_unassign_by_person_or_by_shift(ctest_t *test) {
    staff_answered_shifts by_person = vb_answered(STAFF_TOOL_UNASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    staff_answered_shifts again = vb_answered(STAFF_TOOL_UNASSIGN_SHIFT, STAFF_OUTCOME_UNCHANGED);
    vb_on_event(&by_person, VB_FRI);
    vb_on_event(&again, VB_FRI);
    vb_on_shift(&by_person, VB_BARMAN, 1, VB_ALEX);
    vb_on_shift(&again, VB_BARMAN, 2, 0);
    CHECK(test, vb_scene() && put(VB_BARMAN, 2, VB_SAM) && vb_publish());
    CHECK(test, vb_says(&by_person, "",
                        joined("Unassigned Alex Example (#1) from barman 1.\n", k_fri_header,
                               "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                               "  barman 2 | 21:00-06:00 | Sam Sample (#2) | EUR 70.00\n"
                               "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n  security 1 | 21:45-05:00 | OPEN | no pay\n")));
    CHECK(test, vb_starts_with(&again, "Unchanged: barman 2 was already open.\n"));
}

static void t_an_orphan_keeps_its_people_until_unassigned(ctest_t *test) {
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts unassigned = vb_answered(STAFF_TOOL_UNASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_on_event(&listed, VB_FRI);
    listed.target = STAFF_TARGET_EVENT;
    vb_on_event(&unassigned, VB_FRI);
    vb_on_shift(&unassigned, VB_BARMAN, 1, VB_ALEX);
    CHECK(test, vb_scene() && put(VB_BARMAN, 1, VB_ALEX) && vb_drop_event(VB_FRI) && vb_publish());
    CHECK(test, vb_says(&listed, "",
                        "1 event, 1 shift, 0 open.\n"
                        "(no date) | (removed from the calendar) | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                        "  barman 1 | no times | Alex Example (#1) | EUR 70.00 | kept\n"));
    CHECK(test, vb_drop_row(VB_FRI, VB_BARMAN, 1) && vb_publish());
    CHECK(test, vb_says(&unassigned, "",
                        "Unassigned Alex Example (#1) from barman 1.\n"
                        "(no date) | (removed from the calendar) | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                        "  no shifts\n"));
}

CTEST_SUITE("view_shifts_assign",
            {"a_person_is_put_on_the_shift_named", t_a_person_is_put_on_the_shift_named},
            {"an_overlap_with_another_event_is_allowed_and_reported", t_an_overlap_with_another_event_is_allowed_and_reported},
            {"the_same_assignment_again_is_unchanged", t_the_same_assignment_again_is_unchanged},
            {"times_pay_and_note_change_this_shift_only", t_times_pay_and_note_change_this_shift_only},
            {"a_cleared_note_and_a_pay_of_none_read_plainly", t_a_cleared_note_and_a_pay_of_none_read_plainly},
            {"unassign_by_person_or_by_shift", t_unassign_by_person_or_by_shift},
            {"an_orphan_keeps_its_people_until_unassigned", t_an_orphan_keeps_its_people_until_unassigned})
