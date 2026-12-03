#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_people before;

static void start_with_two(void) {
    money_venue_bench_open();
    money_venue_bench_added(1, "Ana Example", "ana@example.com");
    money_venue_bench_added(2, "Old Example", "");
    before = *money_venue_bench_people();
}

static bool unchanged(void) {
    return memcmp(&before, money_venue_bench_people(), sizeof before) == 0;
}

static void t_added_creates_the_record_and_raises_n_people(ctest_t *test) {
    const money_venue_venue *people;
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    people = money_venue_bench_state();
    CHECK_EQ_U64(test, people->people.n_people, 1);
    CHECK_EQ_U64(test, people->people.person[0].number, 1);
    CHECK_EQ_U64(test, people->people.person[0].active, 1);
    CHECK_EQ_U64(test, people->people.n_rejected, 0);
    CHECK_EQ_I64(test, money_venue_bench_added(2, "Mira Example", ""), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_people, 2);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.person[1].number, 2);
}

static void t_added_stores_the_name_and_the_email_from_the_tails(ctest_t *test) {
    const money_venue_venue *people;
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ана Пример", "ana@example.com"), EVTEST_OK);
    people = money_venue_bench_state();
    CHECK(test, money_venue_bench_is(money_venue_person_name(people, 1), "Ана Пример"));
    CHECK(test, money_venue_bench_is(money_venue_person_email(people, 1), "ana@example.com"));
    CHECK_EQ_U64(test, people->people.person[0].reserved[0] | people->people.person[0].reserved[1] | people->people.person[0].reserved[2], 0);
}

static void t_added_with_no_email_leaves_the_email_empty(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Example", ""), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_person_email(money_venue_bench_state(), 1).len, 0);
    CHECK(test, money_venue_person_active(money_venue_bench_state(), 1));
}

static void t_added_again_replaces_the_name_and_the_email(ctest_t *test) {
    const money_venue_venue *people;
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Again", "again@example.com"), EVTEST_OK);
    people = money_venue_bench_state();
    CHECK(test, money_venue_bench_is(money_venue_person_name(people, 1), "Ana Again"));
    CHECK(test, money_venue_bench_is(money_venue_person_email(people, 1), "again@example.com"));
    CHECK_EQ_U64(test, people->people.n_people, 2);
    CHECK_EQ_U64(test, people->people.n_rejected, 0);
}

static void t_named_changes_only_the_name(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_named(2, "New Example"), EVTEST_OK);
    CHECK(test, money_venue_bench_is(money_venue_person_name(money_venue_bench_state(), 2), "New Example"));
    memcpy(before.person[1].name, money_venue_bench_state()->people.person[1].name, sizeof before.person[1].name);
    CHECK(test, unchanged());
}

static void t_email_set_sets_and_clears_only_the_email(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_email_set(2, "old@example.com"), EVTEST_OK);
    CHECK(test, money_venue_bench_is(money_venue_person_email(money_venue_bench_state(), 2), "old@example.com"));
    CHECK_EQ_I64(test, money_venue_bench_email_set(1, ""), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_person_email(money_venue_bench_state(), 1).len, 0);
    CHECK_EQ_I64(test, money_venue_bench_email_set(2, ""), EVTEST_OK);
    memset(before.person[0].email, 0, sizeof before.person[0].email);
    CHECK(test, unchanged());
}

static void t_removed_clears_only_active(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_removed(1), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.person[0].active, 0);
    before.person[0].active = 0;
    CHECK(test, unchanged());
}

static void t_facts_of_the_other_parts_change_no_person(ctest_t *test) {
    start_with_two();
    CHECK(test, money_venue_bench_event(1, 100, 3700));
    CHECK(test, money_venue_bench_positions());
    CHECK(test, unchanged());
}

CTEST_SUITE("money_venue_people_fold",
    {"added_creates_the_record_and_raises_n_people", t_added_creates_the_record_and_raises_n_people},
    {"added_stores_the_name_and_the_email_from_the_tails", t_added_stores_the_name_and_the_email_from_the_tails},
    {"added_with_no_email_leaves_the_email_empty", t_added_with_no_email_leaves_the_email_empty},
    {"added_again_replaces_the_name_and_the_email", t_added_again_replaces_the_name_and_the_email},
    {"named_changes_only_the_name", t_named_changes_only_the_name},
    {"email_set_sets_and_clears_only_the_email", t_email_set_sets_and_clears_only_the_email},
    {"removed_clears_only_active", t_removed_clears_only_active},
    {"facts_of_the_other_parts_change_no_person", t_facts_of_the_other_parts_change_no_person})
