#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static uint8_t given_name;
static uint8_t given_email;

static void given(uint8_t name, uint8_t email) {
    given_name = name;
    given_email = email;
}

static void start(void) {
    (void)people_bench_open();
    (void)people_bench_person("Ana Example", "ana@example.com");
    (void)people_bench_person("Old Example", "old@example.com");
    (void)people_bench_person("Иван Пример", "");
    people_bench_drop(2);
}

static bool changed(uint32_t person, uint8_t name_given, uint8_t email_given) {
    bench_result result = {.person = person, .tool = PEOPLE_TOOL_UPDATE, .outcome = PEOPLE_OUTCOME_CHANGED,
                           .name_given = name_given, .email_given = email_given};
    return people_bench_answered(people_bench_count() - 1u, &result, NULL);
}

static bool unchanged(uint32_t person, uint8_t name_given, uint8_t email_given) {
    bench_result result = {.person = person, .tool = PEOPLE_TOOL_UPDATE, .outcome = PEOPLE_OUTCOME_UNCHANGED,
                           .name_given = name_given, .email_given = email_given};
    return people_bench_count() == 1 && people_bench_answered(0, &result, NULL);
}

static bool refused(uint32_t index, uint32_t person, uint32_t holder, uint8_t reason) {
    bench_rejection rejection = {.person = person, .holder = holder, .request = PEOPLE_REQUEST_UPDATE, .reason = reason};
    bench_result result = {.person = person, .holder = holder, .tool = PEOPLE_TOOL_UPDATE,
                           .outcome = PEOPLE_OUTCOME_REFUSED, .reason = reason,
                           .name_given = given_name, .email_given = given_email};
    return people_bench_rejected(index, &rejection) && people_bench_answered(index + 1u, &result, NULL);
}

static bool refused_alone(uint32_t person, uint32_t holder, uint8_t reason) {
    return people_bench_count() == 2 && refused(0, person, holder, reason);
}

static void t_update_sets_email_then_name(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(3, "Иван Новак", "ivan@example.com", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK(test, people_bench_email_set(0, 3, "ivan@example.com"));
    CHECK(test, people_bench_named(1, 3, "Иван Новак"));
    CHECK(test, changed(3, 1, 1));
}

static void t_a_refused_email_stops_the_rename(ctest_t *test) {
    bench_result result = {.person = 3, .holder = 1, .tool = PEOPLE_TOOL_UPDATE, .outcome = PEOPLE_OUTCOME_REFUSED,
                           .reason = PEOPLE_REJECT_EMAIL_TAKEN, .name_given = 1, .email_given = 1};
    start();
    CHECK_EQ_I64(test, people_bench_update(3, "Иван Новак", "ANA@example.com", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_REJECTED);
    CHECK(test, people_bench_answered(1, &result, "ANA@example.com"));
}

static void t_a_refused_rename_keeps_the_new_email(ctest_t *test) {
    start();
    given(1, 1);
    CHECK_EQ_I64(test, people_bench_update(3, "Ivan ", "ivan@example.com", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK(test, people_bench_email_set(0, 3, "ivan@example.com"));
    CHECK(test, refused(1, 3, 0, PEOPLE_REJECT_BAD_NAME));
}

static void t_a_removed_person_cannot_be_changed(ctest_t *test) {
    start();
    given(1, 0);
    CHECK_EQ_I64(test, people_bench_update(2, "New Example", NULL, false), EVTEST_OK);
    CHECK(test, refused_alone(2, 0, PEOPLE_REJECT_REMOVED));
    given(0, 1);
    CHECK_EQ_I64(test, people_bench_update(2, NULL, "new@example.com", false), EVTEST_OK);
    CHECK(test, refused_alone(2, 0, PEOPLE_REJECT_REMOVED));
}

static void t_rename_emits_named(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(3, "Иван Новак", NULL, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_named(0, 3, "Иван Новак"));
    CHECK(test, changed(3, 1, 0));
}

static void t_rename_with_the_stored_bytes_emits_nothing(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(1, "Ana Example", NULL, false), EVTEST_OK);
    CHECK(test, unchanged(1, 1, 0));
    CHECK_EQ_I64(test, people_bench_update(1, "ana example", NULL, false), EVTEST_OK);
    CHECK(test, people_bench_named(0, 1, "ana example"));
}

static void t_set_email_emits_email_set_and_clears(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "ivan@example.com", false), EVTEST_OK);
    CHECK(test, people_bench_email_set(0, 3, "ivan@example.com"));
    CHECK(test, changed(3, 0, 1));
    CHECK_EQ_I64(test, people_bench_update(1, NULL, "", false), EVTEST_OK);
    CHECK(test, people_bench_email_set(0, 1, ""));
    CHECK(test, changed(1, 0, 1));
}

static void t_set_email_with_the_stored_bytes_emits_nothing(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(1, NULL, "ana@example.com", false), EVTEST_OK);
    CHECK(test, unchanged(1, 0, 1));
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "", false), EVTEST_OK);
    CHECK(test, unchanged(3, 0, 1));
}

static void t_set_email_to_own_email_in_other_case_emits(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(1, NULL, "Ana@Example.com", false), EVTEST_OK);
    CHECK(test, people_bench_email_set(0, 1, "Ana@Example.com"));
    CHECK(test, changed(1, 0, 1));
}

static void t_set_email_to_the_email_of_a_removed_person_is_accepted(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "OLD@example.com", false), EVTEST_OK);
    CHECK(test, people_bench_email_set(0, 3, "OLD@example.com"));
}

static void t_set_email_taken_carries_the_holder(ctest_t *test) {
    bench_result result = {.person = 3, .holder = 1, .tool = PEOPLE_TOOL_UPDATE, .outcome = PEOPLE_OUTCOME_REFUSED,
                           .reason = PEOPLE_REJECT_EMAIL_TAKEN, .email_given = 1};
    start();
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "ANA@example.com", false), EVTEST_OK);
    CHECK(test, people_bench_answered(1, &result, "ANA@example.com"));
}

static void t_set_email_rejections_in_order(ctest_t *test) {
    start();
    given(0, 1);
    CHECK_EQ_I64(test, people_bench_update(9, NULL, "bad", false), EVTEST_OK);
    CHECK(test, refused_alone(9, 0, PEOPLE_REJECT_NO_PERSON));
    CHECK_EQ_I64(test, people_bench_update(2, NULL, "bad", false), EVTEST_OK);
    CHECK(test, refused_alone(2, 0, PEOPLE_REJECT_REMOVED));
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "no-at-sign", false), EVTEST_OK);
    CHECK(test, refused_alone(3, 0, PEOPLE_REJECT_BAD_EMAIL));
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "a@b@example.com", false), EVTEST_OK);
    CHECK(test, refused_alone(3, 0, PEOPLE_REJECT_BAD_EMAIL));
}

static void t_rename_rejections_in_order(ctest_t *test) {
    start();
    given(1, 0);
    CHECK_EQ_I64(test, people_bench_update(4, "Ana Example", NULL, false), EVTEST_OK);
    CHECK(test, refused_alone(4, 0, PEOPLE_REJECT_NO_PERSON));
    CHECK_EQ_I64(test, people_bench_update(2, "", NULL, false), EVTEST_OK);
    CHECK(test, refused_alone(2, 0, PEOPLE_REJECT_REMOVED));
    CHECK_EQ_I64(test, people_bench_update(1, "", NULL, false), EVTEST_OK);
    CHECK(test, refused_alone(1, 0, PEOPLE_REJECT_BAD_NAME));
    CHECK_EQ_I64(test, people_bench_update(1, "Ana ", NULL, false), EVTEST_OK);
    CHECK(test, refused_alone(1, 0, PEOPLE_REJECT_BAD_NAME));
    CHECK_EQ_I64(test, people_bench_update(1, "Ana\x7F", NULL, false), EVTEST_OK);
    CHECK(test, refused_alone(1, 0, PEOPLE_REJECT_BAD_NAME));
}

static void t_person_zero_is_no_person(ctest_t *test) {
    start();
    given(1, 1);
    CHECK_EQ_I64(test, people_bench_update(0, "Ana Example", "x@example.com", false), EVTEST_OK);
    CHECK(test, refused_alone(0, 0, PEOPLE_REJECT_NO_PERSON));
}

static void t_the_refusal_names_the_request_and_its_person(ctest_t *test) {
    start();
    given(1, 0);
    CHECK_EQ_I64(test, people_bench_update(2, "New Example", NULL, false), EVTEST_OK);
    CHECK(test, refused(0, 2, 0, PEOPLE_REJECT_REMOVED));
}

CTEST_SUITE("people_update",
            {"update_sets_email_then_name", t_update_sets_email_then_name},
            {"a_refused_email_stops_the_rename", t_a_refused_email_stops_the_rename},
            {"a_refused_rename_keeps_the_new_email", t_a_refused_rename_keeps_the_new_email},
            {"a_removed_person_cannot_be_changed", t_a_removed_person_cannot_be_changed},
            {"rename_emits_named", t_rename_emits_named},
            {"rename_with_the_stored_bytes_emits_nothing", t_rename_with_the_stored_bytes_emits_nothing},
            {"set_email_emits_email_set_and_clears", t_set_email_emits_email_set_and_clears},
            {"set_email_with_the_stored_bytes_emits_nothing", t_set_email_with_the_stored_bytes_emits_nothing},
            {"set_email_to_own_email_in_other_case_emits", t_set_email_to_own_email_in_other_case_emits},
            {"set_email_to_the_email_of_a_removed_person_is_accepted",
             t_set_email_to_the_email_of_a_removed_person_is_accepted},
            {"set_email_taken_carries_the_holder", t_set_email_taken_carries_the_holder},
            {"set_email_rejections_in_order", t_set_email_rejections_in_order},
            {"rename_rejections_in_order", t_rename_rejections_in_order},
            {"person_zero_is_no_person", t_person_zero_is_no_person},
            {"the_refusal_names_the_request_and_its_person", t_the_refusal_names_the_request_and_its_person})
