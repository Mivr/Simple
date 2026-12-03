#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_warning[] =
    "Warning: the shift store is full (704 events); events that start now keep following their series defaults.\n";

static bool ends_with_warning(const staff_answered_shifts *answered) {
    bool is_error = true;
    const char *text;
    if (vb_deliver(answered, "", vb_local("2026-12-01", 12, 0), false) != EVTEST_OK) return false;
    text = vb_text(&is_error);
    return text != NULL && strlen(text) > sizeof k_warning && strcmp(text + strlen(text) - (sizeof k_warning - 1u), k_warning) == 0;
}

static void t_a_full_store_refuses_new_events_and_warns(ctest_t *test) {
    staff_answered_shifts refused = vb_answered(STAFF_TOOL_ADD_SHIFT, STAFF_OUTCOME_REFUSED);
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts mine = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts position = vb_answered(STAFF_TOOL_SET_POSITION, STAFF_OUTCOME_UNCHANGED);
    refused.reason = STAFF_SHIFT_REASON_FULL_EVENTS;
    listed.target = STAFF_TARGET_NIGHT;
    listed.from_night = listed.to_night = vb_day("2026-12-06");
    mine.call.ticket.person = VB_ALEX;
    position.position = VB_DOOR;
    CHECK(test, vb_scene() && vb_fill_entries(SHIFTS_EVENTS_CAP) && vb_publish());
    CHECK(test, vb_says(&refused, "", "Refused: the shift store is full (704 events).\n"));
    CHECK(test, ends_with_warning(&listed));
    CHECK(test, vb_says(&mine, "", "0 upcoming shifts for Alex Example (#1).\n"
                                    "Warning: the shift store is full (704 events); events that start now keep following "
                                    "their series defaults.\n"));
    CHECK(test, ends_with_warning(&position));
}

static void t_a_store_one_short_of_full_does_not_warn(ctest_t *test) {
    staff_answered_shifts mine = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    mine.call.ticket.person = VB_ALEX;
    CHECK(test, vb_scene() && vb_fill_entries(SHIFTS_EVENTS_CAP - 1) && vb_publish());
    CHECK(test, vb_says(&mine, "", "0 upcoming shifts for Alex Example (#1).\n"));
}

static void t_a_full_note_store_refuses_a_new_note_before_any_change(ctest_t *test) {
    staff_answered_shifts assign = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_REFUSED);
    staff_answered_shifts add = vb_answered(STAFF_TOOL_ADD_SHIFT, STAFF_OUTCOME_REFUSED);
    assign.reason = add.reason = STAFF_SHIFT_REASON_FULL_NOTES;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&assign, "", "Refused: the note store is full (512 notes); clear notes with an empty note.\n"));
    CHECK(test, vb_says(&add, "", "Refused: the note store is full (512 notes); clear notes with an empty note.\n"));
}

static void t_a_sixty_fifth_series_with_defaults_is_refused(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_SET_DEFAULT_SHIFTS, STAFF_OUTCOME_REFUSED);
    answered.reason = STAFF_SHIFT_REASON_FULL_SERIES;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: 64 series have default shifts already; clear one with an empty list.\n"));
}

CTEST_SUITE("view_shifts_capacity",
            {"a_full_store_refuses_new_events_and_warns", t_a_full_store_refuses_new_events_and_warns},
            {"a_store_one_short_of_full_does_not_warn", t_a_store_one_short_of_full_does_not_warn},
            {"a_full_note_store_refuses_a_new_note_before_any_change",
             t_a_full_note_store_refuses_a_new_note_before_any_change},
            {"a_sixty_fifth_series_with_defaults_is_refused", t_a_sixty_fifth_series_with_defaults_is_refused})
