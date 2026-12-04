#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static const char *tool_name(unsigned index) {
    static const char *const names[] = {"list_contracts", "set_contract", "set_role", "approve_schedule", "export_schedule"};
    return names[index];
}

static bool shown_as_labourtool_wrote_it(uint16_t tool, unsigned byte) {
    staff_answered_records answered = rb_answered(tool, STAFF_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[5] = {'a', 'b', (unsigned char)byte, 'c', 'd'};
    unsigned char wanted[6] = {'a', 'b', (unsigned char)byte, 'c', 'd', '\n'};
    core_str_t shown;
    bool is_error = false;
    if (byte < 0x20u || byte == 0x7Fu) wanted[2] = '?';
    if (rb_deliver_bytes(&answered, tail, sizeof tail, 1) != EVTEST_OK || !rb_rendered(&shown, &is_error)) return false;
    return is_error && shown.len == sizeof wanted && memcmp(shown.ptr, wanted, sizeof wanted) == 0;
}

static void t_user_texts_are_written_as_labourtool_wrote_them(ctest_t *test) {
    static const uint16_t tools[] = {STAFF_TOOL_LIST_CONTRACTS, STAFF_TOOL_SET_CONTRACT, STAFF_TOOL_SET_ROLE,
                                     STAFF_TOOL_APPROVE_SCHEDULE, STAFF_TOOL_EXPORT_SCHEDULE};
    CHECK(test, rb_scene());
    for (unsigned index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        for (unsigned byte = 0; byte < 256u; byte++) {
            CHECK(test, shown_as_labourtool_wrote_it(tools[index], byte));
        }
        CHECK(test, tool_name(index) != NULL);
    }
}

static void t_an_argument_name_with_a_newline_is_shown_with_a_question_mark(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_SET_CONTRACT, STAFF_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, rb_scene());
    CHECK(test, rb_says_error(&answered, "unknown argument: a\nb\x7F.", "unknown argument: a?b?.\n"));
}

static void t_an_error_text_of_the_ask_is_written_with_one_line_end(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_EXPORT_SCHEDULE, STAFF_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, rb_scene());
    CHECK(test, rb_says_error(&answered, "month: give a month as YYYY-MM.", "month: give a month as YYYY-MM.\n"));
}

static void fill_name(char *name, unsigned first) {
    for (unsigned index = 0; index < 60; index++) name[index] = (char)(first + index > 255 ? 1 + (first + index) % 255 : first + index);
    name[60] = 0;
}

static void t_names_of_people_and_positions_are_written_as_they_are(ctest_t *test) {
    staff_answered_records listed = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    staff_contract owner = rb_contract_of(RB_JO, STAFF_KIND_OWNER, "2026-01-01", 0);
    char person[64];
    char position[26];
    char expected[160];
    fill_name(person, 1);
    memcpy(position, person + 60 - 20, 21);
    CHECK(test, rb_scene() && rb_contract(&owner));
    rb_person(RB_JO, person, "jo@example.com", true);
    CHECK(test, rb_position(RB_DJ, position, 100) && rb_role(RB_DJ, STAFF_ROLE_BAR) && rb_publish());
    (void)snprintf(expected, sizeof expected, "Contract 1 | %s (4) | owner", person);
    CHECK(test, rb_contains(&listed, expected));
    (void)snprintf(expected, sizeof expected, "Positions: bar %s; door none;", position);
    CHECK(test, rb_contains(&listed, expected));
}

CTEST_SUITE("view_records_text",
            {"user_texts_are_written_as_labourtool_wrote_them", t_user_texts_are_written_as_labourtool_wrote_them},
            {"an_argument_name_with_a_newline_is_shown_with_a_question_mark",
             t_an_argument_name_with_a_newline_is_shown_with_a_question_mark},
            {"an_error_text_of_the_ask_is_written_with_one_line_end", t_an_error_text_of_the_ask_is_written_with_one_line_end},
            {"names_of_people_and_positions_are_written_as_they_are", t_names_of_people_and_positions_are_written_as_they_are})
