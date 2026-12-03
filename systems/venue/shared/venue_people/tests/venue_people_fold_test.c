#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_people/tests/venue_people_bench.h"

static venue_people_people before;

static void start_with_two(void) {
    venue_people_bench_open();
    venue_people_bench_added(1, "Ana Example", "ana@example.com");
    venue_people_bench_added(2, "Old Example", "");
    before = *venue_people_bench_people();
}

static bool unchanged(void) {
    return memcmp(&before, venue_people_bench_people(), sizeof before) == 0;
}

static void t_added_creates_the_record_and_raises_n_people(ctest_t *test) {
    const venue_people_people *people;
    CHECK(test, venue_people_bench_open());
    CHECK_EQ_I64(test, venue_people_bench_added(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    people = venue_people_bench_people();
    CHECK_EQ_U64(test, people->n_people, 1);
    CHECK_EQ_U64(test, people->person[0].number, 1);
    CHECK_EQ_U64(test, people->person[0].active, 1);
    CHECK_EQ_U64(test, people->n_rejected, 0);
    CHECK_EQ_I64(test, venue_people_bench_added(2, "Mira Example", ""), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_bench_people()->n_people, 2);
    CHECK_EQ_U64(test, venue_people_bench_people()->person[1].number, 2);
}

static void t_added_stores_the_name_and_the_email_from_the_tails(ctest_t *test) {
    const venue_people_people *people;
    CHECK(test, venue_people_bench_open());
    CHECK_EQ_I64(test, venue_people_bench_added(1, "Ана Пример", "ana@example.com"), EVTEST_OK);
    people = venue_people_bench_people();
    CHECK(test, venue_people_bench_is(venue_people_name(people, 1), "Ана Пример"));
    CHECK(test, venue_people_bench_is(venue_people_email(people, 1), "ana@example.com"));
    CHECK_EQ_U64(test, people->person[0].reserved[0] | people->person[0].reserved[1] | people->person[0].reserved[2], 0);
}

static void t_added_with_no_email_leaves_the_email_empty(ctest_t *test) {
    CHECK(test, venue_people_bench_open());
    CHECK_EQ_I64(test, venue_people_bench_added(1, "Ana Example", ""), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_email(venue_people_bench_people(), 1).len, 0);
    CHECK(test, venue_people_active(venue_people_bench_people(), 1));
}

static void t_added_again_replaces_the_name_and_the_email(ctest_t *test) {
    const venue_people_people *people;
    start_with_two();
    CHECK_EQ_I64(test, venue_people_bench_added(1, "Ana Again", "again@example.com"), EVTEST_OK);
    people = venue_people_bench_people();
    CHECK(test, venue_people_bench_is(venue_people_name(people, 1), "Ana Again"));
    CHECK(test, venue_people_bench_is(venue_people_email(people, 1), "again@example.com"));
    CHECK_EQ_U64(test, people->n_people, 2);
    CHECK_EQ_U64(test, people->n_rejected, 0);
}

static void t_named_changes_only_the_name(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, venue_people_bench_named(2, "New Example"), EVTEST_OK);
    CHECK(test, venue_people_bench_is(venue_people_name(venue_people_bench_people(), 2), "New Example"));
    memcpy(before.person[1].name, venue_people_bench_people()->person[1].name, sizeof before.person[1].name);
    CHECK(test, unchanged());
}

static void t_email_set_sets_and_clears_only_the_email(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, venue_people_bench_email_set(2, "old@example.com"), EVTEST_OK);
    CHECK(test, venue_people_bench_is(venue_people_email(venue_people_bench_people(), 2), "old@example.com"));
    CHECK_EQ_I64(test, venue_people_bench_email_set(1, ""), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_email(venue_people_bench_people(), 1).len, 0);
    CHECK_EQ_I64(test, venue_people_bench_email_set(2, ""), EVTEST_OK);
    memset(before.person[0].email, 0, sizeof before.person[0].email);
    CHECK(test, unchanged());
}

static void t_removed_clears_only_active(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, venue_people_bench_removed(1), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_bench_people()->person[0].active, 0);
    before.person[0].active = 0;
    CHECK(test, unchanged());
}

static void t_rejected_is_counted_and_nothing_else_changes(ctest_t *test) {
    start_with_two();
    CHECK_EQ_I64(test, venue_people_bench_rejected(), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_bench_people()->n_rejected, 1);
    before.n_rejected = 1;
    CHECK(test, unchanged());
}

static void t_kinds_the_module_does_not_fold_change_nothing(ctest_t *test) {
    people_seed_next seed = {.next = 64, .done = 1};
    start_with_two();
    CHECK_EQ_I64(test, venue_people_bench_fold(PEOPLE_SEED_NEXT, &seed, sizeof seed, false), EVTEST_OK);
    CHECK(test, unchanged());
}

CTEST_SUITE("venue_people_fold",
    {"added_creates_the_record_and_raises_n_people", t_added_creates_the_record_and_raises_n_people},
    {"added_stores_the_name_and_the_email_from_the_tails", t_added_stores_the_name_and_the_email_from_the_tails},
    {"added_with_no_email_leaves_the_email_empty", t_added_with_no_email_leaves_the_email_empty},
    {"added_again_replaces_the_name_and_the_email", t_added_again_replaces_the_name_and_the_email},
    {"named_changes_only_the_name", t_named_changes_only_the_name},
    {"email_set_sets_and_clears_only_the_email", t_email_set_sets_and_clears_only_the_email},
    {"removed_clears_only_active", t_removed_clears_only_active},
    {"rejected_is_counted_and_nothing_else_changes", t_rejected_is_counted_and_nothing_else_changes},
    {"kinds_the_module_does_not_fold_change_nothing", t_kinds_the_module_does_not_fold_change_nothing})
