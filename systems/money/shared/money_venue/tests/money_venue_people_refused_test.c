#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_people kept;
static money_venue_people expected;

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    people_named named = {.person = 1, .name_bytes = 3};
    unsigned char payload[sizeof named + 3];
    CHECK(test, money_venue_bench_open());
    money_venue_bench_refusing(true);
    CHECK_EQ_I64(test, money_venue_bench_added_step(1, "Ana Example", "ana@example.com"), EVTEST_REFUSED);
    CHECK(test, money_venue_person_active(money_venue_bench_state(), 1));
    CHECK(test, money_venue_bench_is(money_venue_person_name(money_venue_bench_state(), 1), "Ana Example"));
    CHECK(test, money_venue_bench_is(money_venue_person_email(money_venue_bench_state(), 1), "ana@example.com"));
    memcpy(payload, &named, sizeof named);
    memcpy(payload + sizeof named, "Eva", 3);
    CHECK_EQ_I64(test, money_venue_bench_step(MONEY_FOREIGN_PEOPLE_NAMED, payload, sizeof payload), EVTEST_REFUSED);
    CHECK(test, money_venue_bench_is(money_venue_person_name(money_venue_bench_state(), 1), "Eva"));
    CHECK_EQ_U64(test, money_venue_person_count(money_venue_bench_state()), 1);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, 0);
}

static void t_a_refused_email_set_and_removal_are_copied(ctest_t *test) {
    people_removed removed = {.person = 1};
    people_email_set email = {.person = 1, .email_bytes = 0};
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    money_venue_bench_refusing(true);
    CHECK_EQ_I64(test, money_venue_bench_step(MONEY_FOREIGN_PEOPLE_EMAIL_SET, &email, sizeof email), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_venue_person_email(money_venue_bench_state(), 1).len, 0);
    CHECK_EQ_I64(test, money_venue_bench_step(MONEY_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed), EVTEST_REFUSED);
    CHECK(test, !money_venue_person_active(money_venue_bench_state(), 1));
    CHECK(test, money_venue_person_exists(money_venue_bench_state(), 1));
}

static void t_a_refused_step_changes_only_what_the_fact_carries(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    money_venue_bench_refusing(true);
    CHECK_EQ_I64(test, money_venue_bench_added_step(2, "Mira Example", ""), EVTEST_REFUSED);
    money_venue_bench_refusing(false);
    expected = *money_venue_bench_people();
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_added_step(2, "Mira Example", ""), EVTEST_OK);
    CHECK_EQ_MEM(test, money_venue_bench_people(), sizeof expected, &expected, sizeof expected);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added_step(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    CHECK(test, money_venue_bench_is(money_venue_person_name(money_venue_bench_state(), 1), "Ana Example"));
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    money_venue_bench_refusing(true);
    CHECK_EQ_I64(test, money_venue_bench_added_step(1, "Ana Example", "ana@example.com"), EVTEST_REFUSED);
    kept = *money_venue_bench_people();
    CHECK_EQ_I64(test, evtest_kit_refold(money_venue_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, money_venue_bench_people(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("money_venue_people_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_email_set_and_removal_are_copied", t_a_refused_email_set_and_removal_are_copied},
    {"a_refused_step_changes_only_what_the_fact_carries", t_a_refused_step_changes_only_what_the_fact_carries},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})
