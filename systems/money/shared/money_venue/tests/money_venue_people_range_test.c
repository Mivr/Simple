#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/src/money_venue_part.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_people before;
static money_venue_people expected;
static char long_text[PEOPLE_NAME_MAX + 9];

static void start_with_two(void) {
    money_venue_bench_open();
    money_venue_bench_added(1, "Ana Example", "ana@example.com");
    money_venue_bench_added(2, "Old Example", "");
    before = *money_venue_bench_people();
}

static bool only_counted(void) {
    expected = before;
    expected.n_rejected++;
    return memcmp(&expected, money_venue_bench_people(), sizeof expected) == 0;
}

static void t_out_of_range_ids_are_counted_not_applied(ctest_t *test) {
    static const uint32_t persons[] = {0, 4, 129, UINT32_MAX};
    for (uint32_t index = 0; index < 4; index++) {
        start_with_two();
        CHECK_EQ_I64(test, money_venue_bench_added(persons[index], "Skip Example", "skip@example.com"), EVTEST_OK);
        CHECK(test, only_counted());
        start_with_two();
        CHECK_EQ_I64(test, money_venue_bench_named(persons[index], "Ghost Example"), EVTEST_OK);
        CHECK(test, only_counted());
    }
}

static void t_facts_for_an_unknown_person_are_counted(ctest_t *test) {
    static const uint32_t persons[] = {0, 3, 129, UINT32_MAX};
    for (uint32_t index = 0; index < 4; index++) {
        start_with_two();
        CHECK_EQ_I64(test, money_venue_bench_email_set(persons[index], "ghost@example.com"), EVTEST_OK);
        CHECK(test, only_counted());
        start_with_two();
        CHECK_EQ_I64(test, money_venue_bench_removed(persons[index]), EVTEST_OK);
        CHECK(test, only_counted());
    }
}

static void t_a_text_above_64_bytes_is_counted_not_applied(ctest_t *test) {
    memset(long_text, 'n', PEOPLE_NAME_MAX + 8);
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_people_texts(3, long_text, "", true), EVTEST_OK);
    CHECK(test, only_counted());
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_people_texts(3, "", long_text, true), EVTEST_OK);
    CHECK(test, only_counted());
    start_with_two();
    CHECK_EQ_I64(test, money_venue_bench_people_texts(1, "Ana Example", long_text, true), EVTEST_OK);
    CHECK(test, only_counted());
}

static void t_a_tail_that_does_not_fit_its_lengths_is_counted(ctest_t *test) {
    people_added added = {.person = 3, .name_bytes = 4, .email_bytes = 4};
    people_named named = {.person = 1, .name_bytes = 4};
    people_email_set email = {.person = 1, .email_bytes = 4};
    unsigned char bytes[16] = {0};
    ev_bytes tail = {.bytes = bytes, .len = 7};
    ev_bytes longer = {.bytes = bytes, .len = 9};
    start_with_two();
    expected = before;
    money_venue_apply_person_added(&expected, &added, tail);
    money_venue_apply_person_named(&expected, &named, tail);
    money_venue_apply_person_email_set(&expected, &email, tail);
    money_venue_apply_person_added(&expected, &added, longer);
    money_venue_apply_person_named(&expected, &named, longer);
    money_venue_apply_person_email_set(&expected, &email, longer);
    CHECK_EQ_U64(test, expected.n_rejected, 6);
    before.n_rejected = 6;
    CHECK_EQ_MEM(test, &expected, sizeof expected, &before, sizeof before);
}

static void t_a_stored_count_past_the_array_never_indexes_past_it(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    before = *money_venue_bench_people();
    before.n_people = UINT32_MAX;
    CHECK_EQ_I64(test, money_venue_bench_preset_people(&before), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_named(129, "Ghost Example"), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_removed(UINT32_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_added(129, "Ghost Example", ""), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, 3);
    CHECK_EQ_U64(test, money_venue_person_count(money_venue_bench_state()), UINT32_MAX);
    CHECK(test, !money_venue_person_exists(money_venue_bench_state(), 129));
    CHECK(test, money_venue_person_exists(money_venue_bench_state(), 128));
}

static void t_a_stored_count_past_the_array_still_places_person_128(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    before = *money_venue_bench_people();
    before.n_people = UINT32_MAX;
    CHECK_EQ_I64(test, money_venue_bench_preset_people(&before), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_added(128, "Last Example", "last@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.person[127].number, 128);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_people, UINT32_MAX);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, 0);
}

CTEST_SUITE("money_venue_people_range",
    {"out_of_range_ids_are_counted_not_applied", t_out_of_range_ids_are_counted_not_applied},
    {"facts_for_an_unknown_person_are_counted", t_facts_for_an_unknown_person_are_counted},
    {"a_text_above_64_bytes_is_counted_not_applied", t_a_text_above_64_bytes_is_counted_not_applied},
    {"a_tail_that_does_not_fit_its_lengths_is_counted", t_a_tail_that_does_not_fit_its_lengths_is_counted},
    {"a_stored_count_past_the_array_never_indexes_past_it", t_a_stored_count_past_the_array_never_indexes_past_it},
    {"a_stored_count_past_the_array_still_places_person_128", t_a_stored_count_past_the_array_still_places_person_128})
