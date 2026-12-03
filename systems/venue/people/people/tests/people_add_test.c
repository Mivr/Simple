#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static bool refused_with(uint32_t reason, uint32_t holder, const char *text) {
    bench_rejection rejection = {.holder = holder, .request = PEOPLE_REQUEST_ADD, .reason = (uint8_t)reason};
    bench_result result = {.holder = holder, .tool = PEOPLE_TOOL_ADD, .outcome = PEOPLE_OUTCOME_REFUSED,
                           .reason = (uint8_t)reason};
    return people_bench_count() == 2 && people_bench_rejected(0, &rejection) && people_bench_answered(1, &result, text);
}

static bool added_as(uint32_t person, const char *name, const char *email) {
    bench_result result = {.person = person, .tool = PEOPLE_TOOL_ADD, .outcome = PEOPLE_OUTCOME_CHANGED};
    return people_bench_count() == 2 && people_bench_added(0, person, name, email) && people_bench_answered(1, &result, NULL);
}

static void t_adds_a_person_with_an_email(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", false), EVTEST_OK);
    CHECK(test, added_as(1, "Ana Example", "ana@example.com"));
}

static void t_an_empty_email_means_none(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "", false), EVTEST_OK);
    CHECK(test, added_as(1, "Ana Example", ""));
}

static void t_add_without_name_derives_the_local_part(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("", "mira.example@example.com", false), EVTEST_OK);
    CHECK(test, added_as(1, "mira.example", "mira.example@example.com"));
}

static void t_add_with_name_only_emits_added_alone(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", ""), 1);
    CHECK_EQ_I64(test, people_bench_add("Иван Пример", "", false), EVTEST_OK);
    CHECK(test, added_as(2, "Иван Пример", ""));
}

static void t_the_new_id_follows_the_highest_given(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(2);
    people_bench_drop(2);
    CHECK_EQ_I64(test, people_bench_add("Late Example", "late@example.com", false), EVTEST_OK);
    CHECK(test, added_as(3, "Late Example", "late@example.com"));
}

static void t_refuses_a_taken_email_whatever_the_case(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Mira Example", "mira@example.com"), 1);
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 2);
    CHECK_EQ_I64(test, people_bench_add("Ana Twin", "ANA@Example.COM", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_EMAIL_TAKEN, 2, "ANA@Example.COM"));
}

static void t_a_removed_persons_email_is_free_again(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    people_bench_drop(1);
    CHECK_EQ_I64(test, people_bench_add("Ana Again", "ana@example.com", false), EVTEST_OK);
    CHECK(test, added_as(2, "Ana Again", "ana@example.com"));
}

static void t_refuses_the_129th_person(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK_EQ_I64(test, people_bench_add("Late Example", "", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_FULL, 0, NULL));
}

static void t_the_128th_add_succeeds_with_id_128(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP - 1u);
    CHECK_EQ_I64(test, people_bench_add("Last Example", "", false), EVTEST_OK);
    CHECK(test, added_as(PEOPLE_CAP, "Last Example", ""));
}

static void t_add_bad_name_for_no_name_and_no_email(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("", "", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_NAME, 0, NULL));
}

static void t_add_bad_name_for_a_name_that_breaks_the_rule(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add(" Ana", "", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_NAME, 0, NULL));
    CHECK_EQ_I64(test, people_bench_add("Ana\x01", "ana@example.com", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_NAME, 0, NULL));
    CHECK_EQ_I64(test, people_bench_add("Ana\xC0\x80", "", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_NAME, 0, NULL));
}

static void t_add_bad_email_for_an_email_that_breaks_the_rule(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana.example.com", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_EMAIL, 0, NULL));
    CHECK_EQ_I64(test, people_bench_add("", "ana @example.com", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_EMAIL, 0, NULL));
    CHECK_EQ_I64(test, people_bench_add("", "@example.com", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_EMAIL, 0, NULL));
}

static void t_add_reports_the_first_broken_rule(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_add(" Ana", "bad", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_NAME, 0, NULL));
    people_bench_fill(PEOPLE_CAP - 1u);
    CHECK_EQ_I64(test, people_bench_add("Ana", "bad", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_BAD_EMAIL, 0, NULL));
    CHECK_EQ_I64(test, people_bench_add("Ana", "ana@example.com", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_EMAIL_TAKEN, 1, "ana@example.com"));
    CHECK_EQ_I64(test, people_bench_add("Ana", "new@example.com", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_FULL, 0, NULL));
}

static void t_a_taken_email_in_a_full_list_is_refused_as_taken(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK_EQ_I64(test, people_bench_add("Twin", "MEMBER5@example.test", false), EVTEST_OK);
    CHECK(test, refused_with(PEOPLE_REJECT_EMAIL_TAKEN, 5, "MEMBER5@example.test"));
}

static void t_a_name_and_email_above_68_bytes_together_are_added(ctest_t *test) {
    char name[65];
    char email[65];
    memset(name, 'n', 64);
    name[64] = 0;
    memset(email, 'e', 64);
    memcpy(email + 52, "@example.com", 13);
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add(name, email, false), EVTEST_OK);
    CHECK(test, added_as(1, name, email));
}

CTEST_SUITE("people_add",
            {"adds_a_person_with_an_email", t_adds_a_person_with_an_email},
            {"an_empty_email_means_none", t_an_empty_email_means_none},
            {"add_without_name_derives_the_local_part", t_add_without_name_derives_the_local_part},
            {"add_with_name_only_emits_added_alone", t_add_with_name_only_emits_added_alone},
            {"the_new_id_follows_the_highest_given", t_the_new_id_follows_the_highest_given},
            {"refuses_a_taken_email_whatever_the_case", t_refuses_a_taken_email_whatever_the_case},
            {"a_removed_persons_email_is_free_again", t_a_removed_persons_email_is_free_again},
            {"refuses_the_129th_person", t_refuses_the_129th_person},
            {"the_128th_add_succeeds_with_id_128", t_the_128th_add_succeeds_with_id_128},
            {"add_bad_name_for_no_name_and_no_email", t_add_bad_name_for_no_name_and_no_email},
            {"add_bad_name_for_a_name_that_breaks_the_rule", t_add_bad_name_for_a_name_that_breaks_the_rule},
            {"add_bad_email_for_an_email_that_breaks_the_rule", t_add_bad_email_for_an_email_that_breaks_the_rule},
            {"add_reports_the_first_broken_rule", t_add_reports_the_first_broken_rule},
            {"a_taken_email_in_a_full_list_is_refused_as_taken", t_a_taken_email_in_a_full_list_is_refused_as_taken},
            {"a_name_and_email_above_68_bytes_together_are_added", t_a_name_and_email_above_68_bytes_together_are_added})
