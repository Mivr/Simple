#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

typedef struct reason_row {
    uint8_t reason;
    const char *text;
} reason_row;

static const reason_row k_plain[] = {
    {STAFF_SHIFT_REASON_MALFORMED, "the command was malformed."},
    {STAFF_SHIFT_REASON_FULL_POSITIONS, "there are 32 positions already; change one with set_position and its id."},
    {STAFF_SHIFT_REASON_FULL_SERIES, "64 series have default shifts already; clear one with an empty list."},
    {STAFF_SHIFT_REASON_FULL_EVENTS, "the shift store is full (704 events)."},
    {STAFF_SHIFT_REASON_FULL_EVENT, "this event has 16 shifts already."},
    {STAFF_SHIFT_REASON_FULL_NOTES, "the note store is full (512 notes); clear notes with an empty note."},
    {STAFF_SHIFT_REASON_NO_EVENT, "the event is not in the calendar."},
    {STAFF_SHIFT_REASON_NO_SERIES, "the series is not in the calendar."},
    {STAFF_SHIFT_REASON_BAD_TIME, "the shift must end after it starts and lie within a day of the event."},
    {STAFF_SHIFT_REASON_BAD_PAY, "pay must be from 0 to 1000000 cents."},
    {STAFF_SHIFT_REASON_BAD_TEXT, "the text is not allowed."},
    {STAFF_SHIFT_REASON_NAME_TAKEN, "a position with that name exists already."},
    {STAFF_SHIFT_REASON_BAD_DEFAULTS, "a default set holds at most 12 shifts in 12 lines."},
};

static staff_answered_shifts refused(uint16_t tool, uint8_t reason) {
    staff_answered_shifts answered = vb_answered(tool, STAFF_OUTCOME_REFUSED);
    answered.reason = reason;
    return answered;
}

static void t_every_reason_has_its_old_text(ctest_t *test) {
    char expected[256];
    CHECK(test, vb_scene());
    for (size_t index = 0; index < sizeof k_plain / sizeof k_plain[0]; index++) {
        staff_answered_shifts answered = refused(STAFF_TOOL_ASSIGN_SHIFT, k_plain[index].reason);
        strcpy(expected, "Refused: ");
        strcat(expected, k_plain[index].text);
        strcat(expected, "\n");
        CHECK(test, vb_says(&answered, "", expected));
    }
}

static void t_a_default_set_of_too_many_shifts_is_refused(ctest_t *test) {
    staff_answered_shifts answered = refused(STAFF_TOOL_SET_DEFAULT_SHIFTS, STAFF_SHIFT_REASON_BAD_DEFAULTS);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: a default set holds at most 12 shifts in 12 lines.\n"));
}

static void t_a_pay_out_of_range_is_refused(ctest_t *test) {
    staff_answered_shifts answered = refused(STAFF_TOOL_SET_POSITION, STAFF_SHIFT_REASON_BAD_PAY);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: pay must be from 0 to 1000000 cents.\n"));
}

static void t_a_position_that_does_not_exist_is_named_by_its_number(ctest_t *test) {
    staff_answered_shifts answered = refused(STAFF_TOOL_SET_DEFAULT_SHIFTS, STAFF_SHIFT_REASON_NO_POSITION);
    answered.position = 9;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: position 9 does not exist.\n"));
}

static void t_a_text_that_is_not_allowed_is_refused(ctest_t *test) {
    staff_answered_shifts answered = refused(STAFF_TOOL_SET_POSITION, STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: the text is not allowed.\n"));
}

static void t_the_refusals_of_the_assign_rules_name_the_people_and_shifts(ctest_t *test) {
    staff_answered_shifts twice = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_TWICE);
    staff_answered_shifts taken = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_TAKEN);
    staff_answered_shifts unknown = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_NO_PERSON);
    staff_answered_shifts gone = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_NO_SHIFT);
    vb_on_shift(&twice, VB_BARMAN, 1, VB_ALEX);
    vb_on_shift(&taken, VB_BARMAN, 1, VB_ALEX);
    vb_on_shift(&unknown, VB_BARMAN, 1, 99);
    vb_on_shift(&gone, VB_BARMAN, 9, 0);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&twice, "", "Refused: Alex Example (#1) is already on barman 1 of this event.\n"));
    CHECK(test, vb_says(&taken, "", "Refused: barman 1 is taken by Alex Example (#1); unassign it first.\n"));
    CHECK(test, vb_says(&unknown, "", "Refused: person #99 is unknown or not active.\n"));
    CHECK(test, vb_says(&gone, "", "Refused: this event has no barman 9.\n"));
}

static void t_an_unnamed_person_reads_as_a_number_and_a_removed_one_by_name(ctest_t *test) {
    staff_answered_shifts removed = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_TWICE);
    staff_answered_shifts unknown = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_TWICE);
    vb_on_shift(&removed, VB_DJ, 1, VB_ROBIN);
    vb_on_shift(&unknown, VB_DJ, 1, 77);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&removed, "", "Refused: Robin Gone (#5) is already on dj 1 of this event.\n"));
    CHECK(test, vb_says(&unknown, "", "Refused: #77 is already on dj 1 of this event.\n"));
}

static void t_a_position_missing_from_the_roster_is_named_by_its_number(ctest_t *test) {
    staff_answered_shifts answered = refused(STAFF_TOOL_ASSIGN_SHIFT, STAFF_SHIFT_REASON_NO_SHIFT);
    vb_on_shift(&answered, 20, 3, 0);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: this event has no position 20 3.\n"));
}

static void t_the_note_line_says_what_happened_to_the_note(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, VB_BARMAN, 1, VB_ALEX);
    CHECK(test, vb_scene());
    answered.note_outcome = STAFF_NOTE_SET;
    CHECK(test, vb_starts_with(&answered, "Assigned Alex Example (#1) to barman 1.\nNote set.\n2026-12-04 Fri"));
    answered.note_outcome = STAFF_NOTE_CLEARED;
    CHECK(test, vb_starts_with(&answered, "Assigned Alex Example (#1) to barman 1.\nNote cleared.\n2026-12-04 Fri"));
    answered.note_outcome = STAFF_NOTE_UNCHANGED;
    CHECK(test, vb_starts_with(&answered, "Assigned Alex Example (#1) to barman 1.\n2026-12-04 Fri"));
    answered.note_outcome = STAFF_NOTE_NONE;
    CHECK(test, vb_starts_with(&answered, "Assigned Alex Example (#1) to barman 1.\n2026-12-04 Fri"));
}

static void t_a_refused_note_gives_its_reason_after_the_assignment(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, VB_BARMAN, 1, VB_ALEX);
    answered.note_outcome = STAFF_NOTE_REFUSED;
    answered.note_reason = STAFF_SHIFT_REASON_FULL_NOTES;
    CHECK(test, vb_scene());
    CHECK(test, vb_starts_with(&answered, "Assigned Alex Example (#1) to barman 1.\nNote refused: the note store is full (512 "
                                          "notes); clear notes with an empty note.\n2026-12-04 Fri"));
    answered.note_reason = STAFF_SHIFT_REASON_BAD_TEXT;
    CHECK(test, vb_contains(&answered, "Note refused: the text is not allowed.\n"));
    answered.note_reason = STAFF_SHIFT_REASON_NO_SHIFT;
    CHECK(test, vb_contains(&answered, "Note refused: this event has no barman 1.\n"));
}

static void t_a_note_that_could_not_be_recorded_is_told_so(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, VB_BARMAN, 1, VB_ALEX);
    answered.note_outcome = STAFF_NOTE_LAST + 1u;
    CHECK(test, vb_scene());
    CHECK(test, vb_stored_contains(&answered, "Assigned Alex Example (#1) to barman 1.\nNote not set: the change could not be recorded.\n2026-12-04 Fri"));
}

CTEST_SUITE("view_shifts_refusal",
            {"every_reason_has_its_old_text", t_every_reason_has_its_old_text},
            {"a_default_set_of_too_many_shifts_is_refused", t_a_default_set_of_too_many_shifts_is_refused},
            {"a_pay_out_of_range_is_refused", t_a_pay_out_of_range_is_refused},
            {"a_position_that_does_not_exist_is_named_by_its_number", t_a_position_that_does_not_exist_is_named_by_its_number},
            {"a_text_that_is_not_allowed_is_refused", t_a_text_that_is_not_allowed_is_refused},
            {"the_refusals_of_the_assign_rules_name_the_people_and_shifts",
             t_the_refusals_of_the_assign_rules_name_the_people_and_shifts},
            {"an_unnamed_person_reads_as_a_number_and_a_removed_one_by_name",
             t_an_unnamed_person_reads_as_a_number_and_a_removed_one_by_name},
            {"a_position_missing_from_the_roster_is_named_by_its_number", t_a_position_missing_from_the_roster_is_named_by_its_number},
            {"the_note_line_says_what_happened_to_the_note", t_the_note_line_says_what_happened_to_the_note},
            {"a_refused_note_gives_its_reason_after_the_assignment", t_a_refused_note_gives_its_reason_after_the_assignment},
            {"a_note_that_could_not_be_recorded_is_told_so", t_a_note_that_could_not_be_recorded_is_told_so})
