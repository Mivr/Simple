#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

static bool says(uint16_t tool, uint8_t outcome, uint32_t person, const char *text) {
    people_answered answered = people_view_bench_answered(tool, outcome, person);
    view_bench_reply reply = {.is_error = false, .text = text};
    return view_bench_reply_is(&answered, "", &reply);
}

static void t_adds_a_person_with_an_email(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    view_bench_person(1, "Mira Example", "mira@example.com", true);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK(test, says(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_CHANGED, 1, "Added.\nperson 1: Mira Example; email mira@example.com; active\n"));
}

static void t_adds_a_person_without_an_email(ctest_t *test) {
    CHECK(test, view_bench_seed_three());
    CHECK(test, says(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_CHANGED, 3,
                     "Added.\nperson 3: \xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD \xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80; no email; active\n"));
}

static void t_an_add_of_the_last_free_id_is_shown(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    view_bench_people(PEOPLE_CAP - 1u);
    view_bench_person(PEOPLE_CAP, "Last Example", "", true);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK(test, says(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_CHANGED, PEOPLE_CAP, "Added.\nperson 128: Last Example; no email; active\n"));
}

static void t_an_add_shows_the_longest_name_and_email(ctest_t *test) {
    static char name[PEOPLE_NAME_MAX + 1];
    static char email[PEOPLE_EMAIL_MAX + 1];
    static char expected[256];
    memset(name, 'N', PEOPLE_NAME_MAX);
    memset(email, 'e', PEOPLE_EMAIL_MAX);
    name[PEOPLE_NAME_MAX] = 0;
    email[PEOPLE_EMAIL_MAX] = 0;
    CHECK(test, people_view_bench_open());
    view_bench_person(1, name, email, true);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    (void)snprintf(expected, sizeof expected, "Added.\nperson 1: %s; email %s; active\n", name, email);
    CHECK(test, says(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_CHANGED, 1, expected));
}

static void t_sets_an_email(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, says(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_CHANGED, 1, "Updated.\nperson 1: Ana Example; email ana@example.com; active\n"));
}

static void t_an_empty_email_clears_it(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    view_bench_person(1, "Ana Example", "", true);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK(test, says(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_CHANGED, 1, "Updated.\nperson 1: Ana Example; no email; active\n"));
}

static void t_the_same_values_are_no_change(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, says(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_UNCHANGED, 1, "No change.\nperson 1: Ana Example; email ana@example.com; active\n"));
}

static void t_an_update_of_a_person_not_in_the_list_shows_no_line(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, says(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_UNCHANGED, 9, "No change.\n"));
    CHECK(test, says(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_CHANGED, 0, "Updated.\n"));
}

static void t_removes_an_active_person(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    view_bench_person(1, "Ana Example", "ana@example.com", false);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK(test, says(PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_CHANGED, 1, "Removed.\nperson 1: Ana Example; email ana@example.com; removed\n"));
}

static void t_removing_twice_says_already_removed(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, says(PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_UNCHANGED, 2,
                     "Already removed.\nperson 2: Old Example; email old@example.com; removed\n"));
}

CTEST_SUITE("people_view_change",
            {"adds_a_person_with_an_email", t_adds_a_person_with_an_email},
            {"adds_a_person_without_an_email", t_adds_a_person_without_an_email},
            {"an_add_of_the_last_free_id_is_shown", t_an_add_of_the_last_free_id_is_shown},
            {"an_add_shows_the_longest_name_and_email", t_an_add_shows_the_longest_name_and_email},
            {"sets_an_email", t_sets_an_email},
            {"an_empty_email_clears_it", t_an_empty_email_clears_it},
            {"the_same_values_are_no_change", t_the_same_values_are_no_change},
            {"an_update_of_a_person_not_in_the_list_shows_no_line", t_an_update_of_a_person_not_in_the_list_shows_no_line},
            {"removes_an_active_person", t_removes_an_active_person},
            {"removing_twice_says_already_removed", t_removing_twice_says_already_removed})
