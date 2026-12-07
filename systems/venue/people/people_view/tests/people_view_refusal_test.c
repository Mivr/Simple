#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

static bool refused(uint16_t tool, uint8_t reason, uint32_t person, const char *text) {
    people_answered answered = people_view_bench_answered(tool, PEOPLE_OUTCOME_REFUSED, person);
    view_bench_reply reply = {.is_error = true, .text = text};
    answered.reason = reason;
    if (reason > PEOPLE_REJECT_REMOVED) return view_bench_stored_reply_is(&answered, "", &reply);
    return view_bench_reply_is(&answered, "", &reply);
}

typedef struct taken_case {
    uint16_t tool;
    uint32_t person;
    uint32_t holder;
    const char *email;
    const char *text;
} taken_case;

static bool taken(const taken_case *current) {
    people_answered answered = people_view_bench_answered(current->tool, PEOPLE_OUTCOME_REFUSED, current->person);
    view_bench_reply reply = {.is_error = true, .text = current->text};
    answered.reason = PEOPLE_REJECT_EMAIL_TAKEN;
    answered.holder = current->holder;
    return view_bench_reply_is(&answered, current->email, &reply);
}

static void t_a_bad_name_refusal_is_said_in_plain_words(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_ADD, PEOPLE_REJECT_BAD_NAME, 0, "Refused: the name is not valid.\n"));
    CHECK(test, refused(PEOPLE_TOOL_UPDATE, PEOPLE_REJECT_BAD_NAME, 1, "Refused: the name is not valid.\n"));
}

static void t_a_bad_email_refusal_is_said_in_plain_words(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_ADD, PEOPLE_REJECT_BAD_EMAIL, 0, "Refused: the email is not valid.\n"));
    CHECK(test, refused(PEOPLE_TOOL_UPDATE, PEOPLE_REJECT_BAD_EMAIL, 1, "Refused: the email is not valid.\n"));
}

static void t_a_bad_command_refusal_is_not_understood(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_REMOVE, PEOPLE_REJECT_BAD_COMMAND, 1, "Refused: the change was not understood.\n"));
    CHECK(test, refused(PEOPLE_TOOL_ADD, PEOPLE_REJECT_BAD_COMMAND, 0, "Refused: the change was not understood.\n"));
}

static void t_an_unknown_reason_is_not_understood(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    for (uint32_t reason = PEOPLE_REJECT_REMOVED + 1u; reason <= UINT8_MAX; reason++) {
        CHECK(test, refused(PEOPLE_TOOL_UPDATE, (uint8_t)reason, 1, "Refused: the change was not understood.\n"));
    }
}

static void t_a_full_refusal_states_the_capacity(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_ADD, PEOPLE_REJECT_FULL, 0,
                        "Refused: the list of people is full (128 people, removed ones included).\n"));
}

static void t_a_refusal_for_an_unknown_person_has_no_person_line(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_REMOVE, PEOPLE_REJECT_REMOVED, 5, "Refused: person 5 is removed and cannot be changed.\n"));
    taken_case unknown = {PEOPLE_TOOL_UPDATE, 5, 0, "mira@example.com",
                          "Refused: the email mira@example.com already belongs to person 0.\n"};
    CHECK(test, taken(&unknown));
}

static void t_the_largest_person_id_is_refused_as_unknown(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_UPDATE, PEOPLE_REJECT_NO_PERSON, UINT32_MAX, "Refused: there is no person 4294967295.\n"));
}

static void t_a_removed_person_is_refused_with_its_line(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, refused(PEOPLE_TOOL_UPDATE, PEOPLE_REJECT_REMOVED, 2,
                        "Refused: person 2 is removed and cannot be changed.\nperson 2: Old Example; email old@example.com; removed\n"));
}

static void t_a_taken_email_is_refused_and_names_the_holder(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    taken_case added = {PEOPLE_TOOL_ADD, 0, 1, "ANA@example.com",
                        "Refused: the email ANA@example.com already belongs to person 1.\n"
                        "person 1: Ana Example; email ana@example.com; active\n"};
    taken_case updated = {PEOPLE_TOOL_UPDATE, 2, 1, "ana@EXAMPLE.com",
                          "Refused: the email ana@EXAMPLE.com already belongs to person 1.\n"
                          "person 1: Ana Example; email ana@example.com; active\n"};
    CHECK(test, taken(&added));
    CHECK(test, taken(&updated));
}

static void t_a_taken_email_of_the_longest_kind_is_named_whole(ctest_t *test) {
    char email[PEOPLE_EMAIL_MAX + 1];
    char expected[256];
    memset(email, 'e', PEOPLE_EMAIL_MAX);
    email[PEOPLE_EMAIL_MAX] = 0;
    CHECK(test, people_view_bench_open());
    view_bench_person(1, "Ana Example", email, true);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    (void)snprintf(expected, sizeof expected, "Refused: the email %s already belongs to person 1.\nperson 1: Ana Example; email %s; active\n",
                   email, email);
    taken_case longest = {PEOPLE_TOOL_ADD, 0, 1, email, expected};
    CHECK(test, taken(&longest));
}

CTEST_SUITE("people_view_refusal",
            {"a_bad_name_refusal_is_said_in_plain_words", t_a_bad_name_refusal_is_said_in_plain_words},
            {"a_bad_email_refusal_is_said_in_plain_words", t_a_bad_email_refusal_is_said_in_plain_words},
            {"a_bad_command_refusal_is_not_understood", t_a_bad_command_refusal_is_not_understood},
            {"an_unknown_reason_is_not_understood", t_an_unknown_reason_is_not_understood},
            {"a_full_refusal_states_the_capacity", t_a_full_refusal_states_the_capacity},
            {"a_refusal_for_an_unknown_person_has_no_person_line", t_a_refusal_for_an_unknown_person_has_no_person_line},
            {"the_largest_person_id_is_refused_as_unknown", t_the_largest_person_id_is_refused_as_unknown},
            {"a_removed_person_is_refused_with_its_line", t_a_removed_person_is_refused_with_its_line},
            {"a_taken_email_is_refused_and_names_the_holder", t_a_taken_email_is_refused_and_names_the_holder},
            {"a_taken_email_of_the_longest_kind_is_named_whole", t_a_taken_email_of_the_longest_kind_is_named_whole})
