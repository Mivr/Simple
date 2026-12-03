#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static evtest_rc deliver_email_set(uint32_t person, const char *email) {
    people_email_set set = {.person = person, .email_bytes = (uint16_t)strlen(email)};
    return people_bench_deliver(PEOPLE_EMAIL_SET, &set, sizeof set, email);
}

static void t_every_email_change_emits_known_or_gone(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK_EQ_U64(test, people_bench_kind(1), PEOPLE_ANSWERED);
    CHECK(test, people_bench_known(2, 0, 1, "ana@example.com"));
    CHECK_EQ_I64(test, people_bench_update(1, NULL, "Ana@New.example", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK(test, people_bench_known(2, 0, 1, "Ana@New.example"));
    CHECK_EQ_I64(test, people_bench_update(1, NULL, "", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK(test, people_bench_gone(2, 1));
    CHECK_EQ_I64(test, people_bench_remove(1, true), EVTEST_OK);
    CHECK(test, people_bench_gone(2, 1));
}

static void t_a_name_change_announces_nothing(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_update(1, "Ana New", NULL, true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_NAMED);
    CHECK_EQ_U64(test, people_bench_kind(1), PEOPLE_ANSWERED);
}

static void t_an_add_without_an_email_announces_nothing(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_ADDED);
}

static void t_a_taken_email_is_refused_and_announces_nothing(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "twin@example.com"), 1);
    CHECK_EQ_U64(test, people_bench_person("Old Example", "old@example.com"), 2);
    CHECK_EQ_U64(test, people_bench_person("Mira Example", "twin@example.com"), 3);
    CHECK_EQ_I64(test, people_bench_update(2, NULL, "TWIN@example.com", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK_EQ_U64(test, people_bench_kind(1), PEOPLE_ANSWERED);
}

static void t_the_lower_person_wins_a_shared_email(ctest_t *test) {
    people_email_set set = {.person = 1};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_U64(test, people_bench_person("Mira Example", "twin@example.com"), 2);
    CHECK_EQ_I64(test, deliver_email_set(set.person, "twin@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_known(0, 0, 1, "twin@example.com"));
    set.person = 2;
    CHECK_EQ_I64(test, deliver_email_set(set.person, "ana@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_gone(0, 2));
}

static void t_a_shared_email_announces_only_the_one_by_email_answers(ctest_t *test) {
    people_email_set set = {.person = 2};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "twin@example.com"), 1);
    CHECK_EQ_U64(test, people_bench_person("Mira Example", "mira@example.com"), 2);
    CHECK_EQ_I64(test, deliver_email_set(set.person, "twin@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_gone(0, 2));
}

static void t_never_announces_an_empty_or_invalid_email(ctest_t *test) {
    people_email_set set = {.person = 1};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_I64(test, deliver_email_set(set.person, "nope"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_gone(0, 1));
    CHECK_EQ_I64(test, deliver_email_set(set.person, ""), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_gone(0, 1));
}

static void t_an_added_fact_with_a_bad_email_announces_nothing(ctest_t *test) {
    people_added added = {.person = 1, .name_bytes = 3, .email_bytes = 4};
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_ADDED, &added, sizeof added, "Anano@@"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    added.email_bytes = 0;
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_ADDED, &added, sizeof added, "Ana"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
}

static void t_an_added_fact_the_list_cannot_place_announces_nothing(ctest_t *test) {
    people_added added = {.person = 3, .name_bytes = 3, .email_bytes = 9};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_ADDED, &added, sizeof added, "Anax@example"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    added.person = 0;
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_ADDED, &added, sizeof added, "Anax@example"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    added.person = UINT32_MAX;
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_ADDED, &added, sizeof added, "Anax@example"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    added.person = 2;
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_ADDED, &added, sizeof added, "Anax@example"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_known(0, 0, 2, "x@example"));
}

static void t_an_email_set_for_an_unknown_person_announces_nothing(ctest_t *test) {
    people_email_set set = {.person = 5};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_I64(test, deliver_email_set(set.person, "five@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    set.person = 0;
    CHECK_EQ_I64(test, deliver_email_set(set.person, "zero@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
}

static void t_a_removed_person_is_gone_and_person_zero_is_not(ctest_t *test) {
    people_removed removed = {.person = 7};
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_REMOVED, &removed, sizeof removed, NULL), EVTEST_OK);
    CHECK(test, people_bench_gone(0, 7));
    removed.person = 0;
    CHECK_EQ_I64(test, people_bench_deliver(PEOPLE_REMOVED, &removed, sizeof removed, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
}

CTEST_SUITE("people_announce",
            {"every_email_change_emits_known_or_gone", t_every_email_change_emits_known_or_gone},
            {"a_name_change_announces_nothing", t_a_name_change_announces_nothing},
            {"an_add_without_an_email_announces_nothing", t_an_add_without_an_email_announces_nothing},
            {"a_taken_email_is_refused_and_announces_nothing", t_a_taken_email_is_refused_and_announces_nothing},
            {"the_lower_person_wins_a_shared_email", t_the_lower_person_wins_a_shared_email},
            {"a_shared_email_announces_only_the_one_by_email_answers",
             t_a_shared_email_announces_only_the_one_by_email_answers},
            {"never_announces_an_empty_or_invalid_email", t_never_announces_an_empty_or_invalid_email},
            {"an_added_fact_with_a_bad_email_announces_nothing", t_an_added_fact_with_a_bad_email_announces_nothing},
            {"an_added_fact_the_list_cannot_place_announces_nothing",
             t_an_added_fact_the_list_cannot_place_announces_nothing},
            {"an_email_set_for_an_unknown_person_announces_nothing",
             t_an_email_set_for_an_unknown_person_announces_nothing},
            {"a_removed_person_is_gone_and_person_zero_is_not", t_a_removed_person_is_gone_and_person_zero_is_not})
