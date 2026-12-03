#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_unavailable[] = "the staff data is not available\n";
static const char k_unrecorded[] = "the change could not be recorded\n";

static bool broken_reads(const staff_answered_shifts *answered, const char *tail) {
    bool is_error = false;
    const char *text;
    if (vb_deliver(answered, tail, vb_local("2026-12-01", 12, 0), true) != EVTEST_OK) return false;
    text = vb_text(&is_error);
    return is_error && text != NULL && strcmp(text, k_unavailable) == 0;
}

static bool broken_writes(const staff_answered_shifts *answered, const char *tail) {
    bool is_error = false;
    const char *text;
    if (vb_deliver(answered, tail, vb_local("2026-12-01", 12, 0), true) != EVTEST_OK) return false;
    text = vb_text(&is_error);
    return is_error && text != NULL && strcmp(text, k_unrecorded) == 0;
}

static bool reads_of(uint16_t tool, uint8_t outcome) {
    staff_answered_shifts answered = vb_answered(tool, outcome);
    return broken_reads(&answered, "");
}

static bool writes_of(uint16_t tool, uint8_t outcome) {
    staff_answered_shifts answered = vb_answered(tool, outcome);
    return broken_writes(&answered, "");
}

static bool range_broken(uint8_t target, int32_t first, int32_t last) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.target = target;
    answered.from_night = first;
    answered.to_night = last;
    return broken_reads(&answered, "");
}

static void t_a_tool_the_shift_view_does_not_answer_is_broken(ctest_t *test) {
    CHECK(test, vb_scene());
    CHECK(test, reads_of(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ));
    CHECK(test, reads_of(STAFF_TOOL_EXPORT_SCHEDULE, STAFF_OUTCOME_READ));
    CHECK(test, reads_of(STAFF_TOOLS + 3, STAFF_OUTCOME_READ));
}

static void t_an_outcome_a_tool_cannot_give_is_broken(ctest_t *test) {
    CHECK(test, vb_scene());
    CHECK(test, reads_of(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_CHANGED));
    CHECK(test, reads_of(STAFF_TOOL_LIST_POSITIONS, STAFF_OUTCOME_REFUSED));
    CHECK(test, reads_of(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_UNCHANGED));
    CHECK(test, writes_of(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_READ));
    CHECK(test, writes_of(STAFF_TOOL_ADD_SHIFT, STAFF_OUTCOME_UNCHANGED));
    CHECK(test, writes_of(STAFF_TOOL_REMOVE_SHIFT, STAFF_OUTCOME_UNCHANGED));
    CHECK(test, writes_of(STAFF_TOOL_SET_POSITION, STAFF_OUTCOME_READ));
}

static void t_an_outcome_past_the_last_is_broken(ctest_t *test) {
    CHECK(test, vb_scene());
    CHECK(test, writes_of(STAFF_TOOL_SET_DEFAULT_SHIFTS, STAFF_OUTCOME_BAD_ARGUMENTS + 1u));
    CHECK(test, reads_of(STAFF_TOOL_LIST_DEFAULT_SHIFTS, 0));
}

static void t_bad_arguments_without_a_text_are_broken(ctest_t *test) {
    CHECK(test, vb_scene());
    CHECK(test, writes_of(STAFF_TOOL_UNASSIGN_SHIFT, STAFF_OUTCOME_BAD_ARGUMENTS));
    CHECK(test, reads_of(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_BAD_ARGUMENTS));
}

static void t_a_list_that_names_no_known_event_is_broken(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts with_person = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.target = with_person.target = STAFF_TARGET_EVENT;
    vb_on_event(&answered, "00000000-0000-4000-8000-0000000000aa");
    vb_on_event(&with_person, VB_FRI);
    with_person.person = VB_ALEX;
    CHECK(test, vb_scene());
    CHECK(test, broken_reads(&answered, ""));
    CHECK(test, broken_reads(&with_person, ""));
}

static void t_a_range_of_nights_that_does_not_hold_is_broken(ctest_t *test) {
    CHECK(test, vb_scene());
    CHECK(test, range_broken(STAFF_TARGET_RANGE, 100, 99) && range_broken(STAFF_TARGET_RANGE, 100, 131));
    CHECK(test, range_broken(STAFF_TARGET_NIGHT, 100, 101) && range_broken(STAFF_TARGET_RANGE, -1, 5));
    CHECK(test, range_broken(STAFF_TARGET_RANGE, VIEW_SHIFTS_NIGHT_MAX - 30, VIEW_SHIFTS_NIGHT_MAX + 1));
}

static void t_a_range_of_thirty_one_nights_is_listed(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.target = STAFF_TARGET_RANGE;
    answered.from_night = vb_day("2027-01-01");
    answered.to_night = vb_day("2027-01-31");
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "0 events from 2027-01-01 to 2027-01-31, 0 shifts, 0 open.\n"));
}

static void t_a_position_missing_from_the_roster_is_broken(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_SET_POSITION, STAFF_OUTCOME_CHANGED);
    answered.position = 31;
    CHECK(test, vb_scene());
    CHECK(test, broken_writes(&answered, ""));
}

static void t_a_caller_without_a_person_gets_the_unavailable_text(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    answered.call.ticket.person = 0;
    CHECK(test, vb_scene());
    CHECK(test, broken_reads(&answered, ""));
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_BAD_ARGUMENTS);
    const vb_direct_run *run;
    core_str_t shown;
    bool is_error = false;
    CHECK(test, vb_scene());
    answered.text_bytes = 3;
    run = vb_direct(&answered, "abcd", 4, true);
    CHECK(test, vb_direct_text(run, &shown, &is_error) && is_error);
    CHECK(test, shown.len == strlen(k_unrecorded) && memcmp(shown.ptr, k_unrecorded, shown.len) == 0);
}

static void t_a_missing_scratch_is_broken(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_POSITIONS, STAFF_OUTCOME_READ);
    const vb_direct_run *run;
    core_str_t shown;
    bool is_error = false;
    CHECK(test, vb_scene());
    run = vb_direct(&answered, "", 0, false);
    CHECK(test, vb_direct_text(run, &shown, &is_error) && is_error);
    CHECK(test, shown.len == strlen(k_unavailable) && memcmp(shown.ptr, k_unavailable, shown.len) == 0);
}

static void t_a_stored_count_past_the_arrays_is_read_within_them(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    vb_roster()->n_events = 100000;
    vb_roster()->n_series = 100000;
    CHECK(test, vb_scene());
    vb_roster()->n_events = 100000;
    vb_roster()->n_series = 100000;
    CHECK(test, vb_publish());
    CHECK(test, vb_starts_with(&answered, "3 events from 2026-12-01 to 2026-12-07"));
}

CTEST_SUITE("view_shifts_broken",
            {"a_tool_the_shift_view_does_not_answer_is_broken", t_a_tool_the_shift_view_does_not_answer_is_broken},
            {"an_outcome_a_tool_cannot_give_is_broken", t_an_outcome_a_tool_cannot_give_is_broken},
            {"an_outcome_past_the_last_is_broken", t_an_outcome_past_the_last_is_broken},
            {"bad_arguments_without_a_text_are_broken", t_bad_arguments_without_a_text_are_broken},
            {"a_list_that_names_no_known_event_is_broken", t_a_list_that_names_no_known_event_is_broken},
            {"a_range_of_nights_that_does_not_hold_is_broken", t_a_range_of_nights_that_does_not_hold_is_broken},
            {"a_range_of_thirty_one_nights_is_listed", t_a_range_of_thirty_one_nights_is_listed},
            {"a_position_missing_from_the_roster_is_broken", t_a_position_missing_from_the_roster_is_broken},
            {"a_caller_without_a_person_gets_the_unavailable_text", t_a_caller_without_a_person_gets_the_unavailable_text},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_missing_scratch_is_broken", t_a_missing_scratch_is_broken},
            {"a_stored_count_past_the_arrays_is_read_within_them", t_a_stored_count_past_the_arrays_is_read_within_them})
