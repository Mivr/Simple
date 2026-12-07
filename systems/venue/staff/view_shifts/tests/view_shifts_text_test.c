#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static bool shown_as_shifttool_wrote_it(unsigned byte) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[5] = {'a', 'b', (unsigned char)byte, 'c', 'd'};
    unsigned char wanted[6] = {'a', 'b', (unsigned char)byte, 'c', 'd', '\n'};
    core_str_t shown;
    bool is_error = false;
    if (byte < 0x20u || byte == 0x7Fu) wanted[2] = '?';
    if (vb_deliver_bytes(&answered, tail, sizeof tail, 1) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return is_error && shown.len == sizeof wanted && memcmp(shown.ptr, wanted, sizeof wanted) == 0;
}

static void t_user_texts_are_written_as_shifttool_wrote_them(ctest_t *test) {
    CHECK(test, vb_scene());
    for (unsigned byte = 0; byte < 256u; byte++) CHECK(test, shown_as_shifttool_wrote_it(byte));
}

static void t_a_lone_byte_is_masked_the_same_way(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[1];
    core_str_t shown;
    bool is_error = false;
    CHECK(test, vb_scene());
    for (unsigned byte = 0; byte < 256u; byte++) {
        tail[0] = (unsigned char)byte;
        CHECK(test, vb_deliver_bytes(&answered, tail, 1, 1) == EVTEST_OK && vb_rendered(&shown, &is_error));
        CHECK(test, shown.len == 2u && shown.ptr[1] == '\n');
        CHECK(test, (unsigned char)shown.ptr[0] == ((byte < 0x20u || byte == 0x7Fu) ? (unsigned)'?' : byte));
    }
}

static void t_a_newline_inside_an_argument_text_is_shown_as_a_question_mark(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_SET_POSITION, STAFF_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, vb_scene());
    CHECK(test, vb_says_error(&answered, "unknown position a\nb; list_positions shows them",
                              "unknown position a?b; list_positions shows them\n"));
}

static void t_names_of_people_events_and_positions_are_written_as_they_are(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_event_spec event = {VB_SUN, "2026-12-06", 18, 0, 240, "Sun \x01\x7F \xC3\xA9", NULL, 0};
    vb_on_event(&answered, VB_SUN);
    vb_on_shift(&answered, VB_DOOR, 1, VB_JO);
    CHECK(test, vb_scene());
    vb_person(VB_JO, "Jo \x02 \xD0\x96", "jo@example.com", true);
    CHECK(test, view_shifts_vb_event(&event) && vb_position(VB_DOOR, "do\x03r\xFF", 6000) && vb_publish());
    CHECK(test, vb_starts_with(&answered,
                               "Assigned Jo \x02 \xD0\x96 (#4) to do\x03r\xFF 1.\n"
                               "2026-12-06 Sun 18:00-22:00 | Sun \x01\x7F \xC3\xA9 | series none"));
}

static void t_a_note_is_written_as_it_is(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_row_spec row = {VB_FRI, VB_BARMAN, 1, 0, VB_ALEX};
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, VB_BARMAN, 1, VB_ALEX);
    CHECK(test, vb_scene() && vb_row(&row) && vb_note(VB_FRI, VB_BARMAN, 1, "k\x01y\xFF") && vb_publish());
    CHECK(test, vb_contains(&answered, "| EUR 70.00 | note: k\x01y\xFF\n"));
}

CTEST_SUITE("view_shifts_text",
            {"user_texts_are_written_as_shifttool_wrote_them", t_user_texts_are_written_as_shifttool_wrote_them},
            {"a_lone_byte_is_masked_the_same_way", t_a_lone_byte_is_masked_the_same_way},
            {"a_newline_inside_an_argument_text_is_shown_as_a_question_mark",
             t_a_newline_inside_an_argument_text_is_shown_as_a_question_mark},
            {"names_of_people_events_and_positions_are_written_as_they_are",
             t_names_of_people_events_and_positions_are_written_as_they_are},
            {"a_note_is_written_as_it_is", t_a_note_is_written_as_it_is})
