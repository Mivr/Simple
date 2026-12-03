#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_people/tests/venue_people_bench.h"

static char long_text[80];

static core_str_t text(const char *value) {
    return core_str_from_cstr(value);
}

static const venue_people_people *start(void) {
    venue_people_bench_open();
    venue_people_bench_added(1, "Ana Example", "ana@example.com");
    venue_people_bench_added(2, "Old Example", "old@example.com");
    venue_people_bench_added(3, "Иван Пример", "");
    venue_people_bench_removed(2);
    return venue_people_bench_people();
}

static void t_by_email_finds_only_active_people(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK_EQ_U64(test, venue_people_by_email(people, text("old@example.com")), 0);
    CHECK_EQ_I64(test, venue_people_bench_added(4, "Old Again", "old@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_by_email(people, text("old@example.com")), 4);
    CHECK_EQ_U64(test, venue_people_by_email(people, text("ana@example.com")), 1);
}

static void t_by_email_finds_in_other_case(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK_EQ_U64(test, venue_people_by_email(people, text("ANA@EXAMPLE.COM")), 1);
    CHECK_EQ_U64(test, venue_people_by_email(people, text("Ana@Example.Com")), 1);
    CHECK_EQ_U64(test, venue_people_by_email(people, text("ana@example.org")), 0);
}

static void t_by_email_does_not_trim(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK_EQ_U64(test, venue_people_by_email(people, text("ana@example.com\n")), 0);
    CHECK_EQ_U64(test, venue_people_by_email(people, text(" ana@example.com")), 0);
}

static void t_by_email_returns_0_for_empty_null_and_65_bytes(ctest_t *test) {
    const venue_people_people *people = start();
    core_str_t long_email = {long_text, 65};
    memset(long_text, 'a', sizeof long_text);
    long_text[1] = '@';
    CHECK_EQ_U64(test, venue_people_by_email(people, text("")), 0);
    CHECK_EQ_U64(test, venue_people_by_email(people, (core_str_t){NULL, 0}), 0);
    CHECK_EQ_U64(test, venue_people_by_email(people, (core_str_t){NULL, 15}), 0);
    CHECK_EQ_U64(test, venue_people_by_email(NULL, text("ana@example.com")), 0);
    CHECK_EQ_U64(test, venue_people_by_email(people, long_email), 0);
}

static void t_by_email_does_not_find_a_person_without_email(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK(test, venue_people_active(people, 3));
    CHECK_EQ_U64(test, venue_people_email(people, 3).len, 0);
    CHECK_EQ_U64(test, venue_people_by_email(people, (core_str_t){people->person[2].email, 0}), 0);
}

static void t_holder_skips_the_person_named_as_except(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK_EQ_I64(test, venue_people_bench_added(4, "Ana Twin", "ANA@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_holder(people, text("ana@example.com"), 0), 1);
    CHECK_EQ_U64(test, venue_people_holder(people, text("ana@example.com"), 1), 4);
    CHECK_EQ_U64(test, venue_people_holder(people, text("ana@example.com"), 4), 1);
    CHECK_EQ_U64(test, venue_people_holder(NULL, text("ana@example.com"), 0), 0);
}

static void t_exists_and_active_for_0_removed_and_unknown(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK(test, !venue_people_exists(people, 0));
    CHECK(test, !venue_people_active(people, 0));
    CHECK(test, venue_people_exists(people, 1));
    CHECK(test, venue_people_active(people, 1));
    CHECK(test, venue_people_exists(people, 2));
    CHECK(test, !venue_people_active(people, 2));
    CHECK(test, !venue_people_exists(people, 4));
    CHECK(test, !venue_people_active(people, 4));
    CHECK(test, !venue_people_exists(people, UINT32_MAX));
}

static void t_exists_and_active_for_a_null_list(ctest_t *test) {
    CHECK(test, !venue_people_exists(NULL, 1));
    CHECK(test, !venue_people_active(NULL, 1));
}

static void t_name_and_email_for_0_removed_and_unknown(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK(test, venue_people_bench_is(venue_people_name(people, 2), "Old Example"));
    CHECK(test, venue_people_bench_is(venue_people_email(people, 2), "old@example.com"));
    CHECK(test, venue_people_bench_is(venue_people_name(people, 3), "Иван Пример"));
    CHECK_EQ_U64(test, venue_people_name(people, 0).len + venue_people_email(people, 0).len, 0);
    CHECK_EQ_U64(test, venue_people_name(people, 4).len + venue_people_email(people, 4).len, 0);
    CHECK_EQ_U64(test, venue_people_name(NULL, 1).len + venue_people_email(NULL, 1).len, 0);
}

static void t_name_is_a_view_into_the_state(ctest_t *test) {
    const venue_people_people *people = start();
    CHECK(test, venue_people_name(people, 1).ptr == people->person[0].name);
    CHECK(test, venue_people_email(people, 1).ptr == people->person[0].email);
}

static void t_a_full_64_byte_name_has_no_terminator(ctest_t *test) {
    char name[65];
    memset(name, 'n', 64);
    name[64] = 0;
    CHECK(test, venue_people_bench_open());
    CHECK_EQ_I64(test, venue_people_bench_added(1, name, name), EVTEST_OK);
    CHECK_EQ_U64(test, venue_people_name(venue_people_bench_people(), 1).len, 64);
    CHECK_EQ_U64(test, venue_people_email(venue_people_bench_people(), 1).len, 64);
    CHECK(test, memcmp(venue_people_name(venue_people_bench_people(), 1).ptr, name, 64) == 0);
}

static void t_count_and_iteration_in_id_order(ctest_t *test) {
    static const char *const names[] = {"Ana Example", "Old Example", "Иван Пример"};
    const venue_people_people *people = start();
    CHECK_EQ_U64(test, venue_people_count(people), 3);
    CHECK_EQ_U64(test, venue_people_count(NULL), 0);
    for (uint32_t person = 1; person <= venue_people_count(people); person++) {
        CHECK(test, venue_people_bench_is(venue_people_name(people, person), names[person - 1u]));
    }
}

CTEST_SUITE("venue_people_select",
    {"by_email_finds_only_active_people", t_by_email_finds_only_active_people},
    {"by_email_finds_in_other_case", t_by_email_finds_in_other_case},
    {"by_email_does_not_trim", t_by_email_does_not_trim},
    {"by_email_returns_0_for_empty_null_and_65_bytes", t_by_email_returns_0_for_empty_null_and_65_bytes},
    {"by_email_does_not_find_a_person_without_email", t_by_email_does_not_find_a_person_without_email},
    {"holder_skips_the_person_named_as_except", t_holder_skips_the_person_named_as_except},
    {"exists_and_active_for_0_removed_and_unknown", t_exists_and_active_for_0_removed_and_unknown},
    {"exists_and_active_for_a_null_list", t_exists_and_active_for_a_null_list},
    {"name_and_email_for_0_removed_and_unknown", t_name_and_email_for_0_removed_and_unknown},
    {"name_is_a_view_into_the_state", t_name_is_a_view_into_the_state},
    {"a_full_64_byte_name_has_no_terminator", t_a_full_64_byte_name_has_no_terminator},
    {"count_and_iteration_in_id_order", t_count_and_iteration_in_id_order})
