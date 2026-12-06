#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { PEOPLE_SHAPE_HEAD = 1, PEOPLE_SHAPE_PERSON = 2, PEOPLE_SHAPE_FAIL = 3 };

enum { PEOPLE_KEY_PERSON = 1, PEOPLE_KEY_NAME, PEOPLE_KEY_EMAIL, PEOPLE_KEY_COUNT, PEOPLE_KEY_TEXT };

enum { PEOPLE_COUNT = 2 };

typedef struct people_person {
    const char *name;
    const char *email;
    bool active;
} people_person;

typedef struct people_view_subject {
    const people_person *people;
    uint32_t count;
    uint32_t person;
    bool changed;
    bool include_removed;
    const char *failure;
} people_view_subject;

static const people_person people_state[PEOPLE_COUNT] = {
    {"Ana Example", "ana@example.com", true},
    {"Old Example", "old@example.com", false},
};

static void people_view_person_line(rows *builder, const people_view_subject *subject, uint32_t person) {
    const people_person *entry;
    core_str_t email;
    if (person == 0 || person > subject->count) return;
    entry = &subject->people[person - 1];
    email = core_str_from_cstr(entry->email);
    rows_begin(builder, PEOPLE_SHAPE_PERSON);
    rows_literal(builder, "person ");
    rows_unsigned(builder, PEOPLE_KEY_PERSON, person);
    rows_literal(builder, ": ");
    rows_text(builder, PEOPLE_KEY_NAME, core_str_from_cstr(entry->name));
    rows_literal(builder, email.len > 0 ? "; email " : "; no email");
    if (email.len > 0) rows_text(builder, PEOPLE_KEY_EMAIL, email);
    rows_literal(builder, entry->active ? "; active\n" : "; removed\n");
}

static void people_view_fill_removed(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_SHAPE_HEAD);
    rows_literal(builder, view_subject->changed ? "Removed.\n" : "Already removed.\n");
    people_view_person_line(builder, view_subject, view_subject->person);
}

static void people_view_fill_no_person(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_SHAPE_FAIL);
    rows_literal(builder, "Refused: there is no person ");
    rows_unsigned(builder, PEOPLE_KEY_PERSON, view_subject->person);
    rows_literal(builder, ".\n");
}

static void people_view_fill_failure(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_SHAPE_FAIL);
    rows_text(builder, PEOPLE_KEY_TEXT, core_str_from_cstr(view_subject->failure));
}

static uint32_t people_view_active(const people_view_subject *subject) {
    uint32_t active = 0;
    for (uint32_t person = 1; person <= subject->count; person++) active += subject->people[person - 1].active ? 1u : 0u;
    return active;
}

static void people_view_list_head(rows *builder, const people_view_subject *subject) {
    uint32_t active = people_view_active(subject);
    rows_begin(builder, PEOPLE_SHAPE_HEAD);
    if (!subject->include_removed) {
        rows_literal(builder, "Active people: ");
        rows_unsigned(builder, PEOPLE_KEY_COUNT, active);
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, "People: ");
    rows_unsigned(builder, PEOPLE_KEY_COUNT, subject->count);
    rows_literal(builder, " (");
    rows_unsigned(builder, PEOPLE_KEY_COUNT, active);
    rows_literal(builder, " active, ");
    rows_unsigned(builder, PEOPLE_KEY_COUNT, subject->count - active);
    rows_literal(builder, " removed).\n");
}

static void people_view_fill_list(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    people_view_list_head(builder, view_subject);
    for (uint32_t person = 1; person <= view_subject->count; person++) {
        if (view_subject->include_removed || view_subject->people[person - 1].active) {
            people_view_person_line(builder, view_subject, person);
        }
    }
}

static people_view_subject people_subject(uint32_t person, bool changed) {
    return (people_view_subject){.people = people_state, .count = PEOPLE_COUNT, .person = person, .changed = changed};
}

static void t_remove_of_an_active_person_says_removed(ctest_t *test) {
    people_view_subject subject = people_subject(2, true);
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_removed, &subject),
                 "Removed.\nperson 2: Old Example; email old@example.com; removed\n");
}

static void t_remove_again_says_already_removed(ctest_t *test) {
    people_view_subject subject = people_subject(2, false);
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_removed, &subject),
                 "Already removed.\nperson 2: Old Example; email old@example.com; removed\n");
}

static void t_remove_of_no_such_person_is_refused(ctest_t *test) {
    people_view_subject subject = people_subject(3, false);
    const kit_answer *answer = kit_reply(people_view_fill_no_person, &subject, 1);
    CHECK_EQ_STR(test, answer->text, "Refused: there is no person 3.\n");
    CHECK_EQ_U64(test, answer->fixed.is_error, 1);
}

static void t_argument_failures_pass_the_ask_text_unchanged(ctest_t *test) {
    static const char *const failures[] = {"person is required", "person must be an integer from 1 to 4294967295",
                                           "unknown argument; the argument is person",
                                           "include_removed must be true or false",
                                           "unknown argument; the argument is include_removed"};
    for (size_t index = 0; index < sizeof failures / sizeof failures[0]; index++) {
        people_view_subject subject = people_subject(0, false);
        subject.failure = failures[index];
        CHECK_EQ_STR(test, kit_text_of(people_view_fill_failure, &subject), failures[index]);
    }
}

static void t_list_shows_the_active_people(ctest_t *test) {
    people_view_subject subject = people_subject(0, false);
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_list, &subject),
                 "Active people: 1.\nperson 1: Ana Example; email ana@example.com; active\n");
}

static void t_list_with_removed_shows_everyone(ctest_t *test) {
    people_view_subject subject = people_subject(0, false);
    subject.include_removed = true;
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_list, &subject),
                 "People: 2 (1 active, 1 removed).\n"
                 "person 1: Ana Example; email ana@example.com; active\n"
                 "person 2: Old Example; email old@example.com; removed\n");
}

static void t_a_person_without_email_says_no_email(ctest_t *test) {
    static const people_person nobody[1] = {{"Mila Example", "", true}};
    people_view_subject subject = {.people = nobody, .count = 1, .person = 1, .changed = true};
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_removed, &subject),
                 "Removed.\nperson 1: Mila Example; no email; active\n");
}

static void t_the_people_replies_take_64_lines_of_view_code(ctest_t *test) {
    people_view_subject removed = people_subject(2, true);
    people_view_subject missing = people_subject(3, false);
    people_view_subject everyone = people_subject(0, false);
    everyone.include_removed = true;
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_removed, &removed),
                 "Removed.\nperson 2: Old Example; email old@example.com; removed\n");
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_no_person, &missing), "Refused: there is no person 3.\n");
    CHECK_EQ_STR(test, kit_text_of(people_view_fill_list, &everyone),
                 "People: 2 (1 active, 1 removed).\n"
                 "person 1: Ana Example; email ana@example.com; active\n"
                 "person 2: Old Example; email old@example.com; removed\n");
}

CTEST_SUITE("rows_people", {"remove_of_an_active_person_says_removed", t_remove_of_an_active_person_says_removed},
            {"remove_again_says_already_removed", t_remove_again_says_already_removed},
            {"remove_of_no_such_person_is_refused", t_remove_of_no_such_person_is_refused},
            {"argument_failures_pass_the_ask_text_unchanged", t_argument_failures_pass_the_ask_text_unchanged},
            {"list_shows_the_active_people", t_list_shows_the_active_people},
            {"list_with_removed_shows_everyone", t_list_with_removed_shows_everyone},
            {"a_person_without_email_says_no_email", t_a_person_without_email_says_no_email},
            {"the_people_replies_take_64_lines_of_view_code", t_the_people_replies_take_64_lines_of_view_code})
