#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static const money_venue_venue *start(void) {
    money_venue_bench_open();
    money_venue_bench_added(1, "Ana Example", "ana@example.com");
    money_venue_bench_added(2, "Old Example", "old@example.com");
    money_venue_bench_added(3, "Иван Пример", "");
    money_venue_bench_removed(2);
    return money_venue_bench_state();
}

static void t_exists_and_active_for_0_removed_and_unknown(ctest_t *test) {
    const money_venue_venue *people = start();
    CHECK(test, !money_venue_person_exists(people, 0));
    CHECK(test, !money_venue_person_active(people, 0));
    CHECK(test, money_venue_person_exists(people, 1));
    CHECK(test, money_venue_person_active(people, 1));
    CHECK(test, money_venue_person_exists(people, 2));
    CHECK(test, !money_venue_person_active(people, 2));
    CHECK(test, !money_venue_person_exists(people, 4));
    CHECK(test, !money_venue_person_active(people, 4));
    CHECK(test, !money_venue_person_exists(people, UINT32_MAX));
}

static void t_exists_and_active_for_a_null_list(ctest_t *test) {
    CHECK(test, !money_venue_person_exists(NULL, 1));
    CHECK(test, !money_venue_person_active(NULL, 1));
}

static void t_name_and_email_for_0_removed_and_unknown(ctest_t *test) {
    const money_venue_venue *people = start();
    CHECK(test, money_venue_bench_is(money_venue_person_name(people, 2), "Old Example"));
    CHECK(test, money_venue_bench_is(money_venue_person_email(people, 2), "old@example.com"));
    CHECK(test, money_venue_bench_is(money_venue_person_name(people, 3), "Иван Пример"));
    CHECK_EQ_U64(test, money_venue_person_name(people, 0).len + money_venue_person_email(people, 0).len, 0);
    CHECK_EQ_U64(test, money_venue_person_name(people, 4).len + money_venue_person_email(people, 4).len, 0);
    CHECK_EQ_U64(test, money_venue_person_name(NULL, 1).len + money_venue_person_email(NULL, 1).len, 0);
}

static void t_name_is_a_view_into_the_state(ctest_t *test) {
    const money_venue_venue *people = start();
    CHECK(test, money_venue_person_name(people, 1).ptr == people->people.person[0].name);
    CHECK(test, money_venue_person_email(people, 1).ptr == people->people.person[0].email);
}

static void t_a_full_64_byte_name_has_no_terminator(ctest_t *test) {
    char name[65];
    memset(name, 'n', 64);
    name[64] = 0;
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_added(1, name, name), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_person_name(money_venue_bench_state(), 1).len, 64);
    CHECK_EQ_U64(test, money_venue_person_email(money_venue_bench_state(), 1).len, 64);
    CHECK(test, memcmp(money_venue_person_name(money_venue_bench_state(), 1).ptr, name, 64) == 0);
}

static void t_count_and_iteration_in_id_order(ctest_t *test) {
    static const char *const names[] = {"Ana Example", "Old Example", "Иван Пример"};
    const money_venue_venue *people = start();
    CHECK_EQ_U64(test, money_venue_person_count(people), 3);
    CHECK_EQ_U64(test, money_venue_person_count(NULL), 0);
    for (uint32_t person = 1; person <= money_venue_person_count(people); person++) {
        CHECK(test, money_venue_bench_is(money_venue_person_name(people, person), names[person - 1u]));
    }
}

CTEST_SUITE("money_venue_people_select",
    {"exists_and_active_for_0_removed_and_unknown", t_exists_and_active_for_0_removed_and_unknown},
    {"exists_and_active_for_a_null_list", t_exists_and_active_for_a_null_list},
    {"name_and_email_for_0_removed_and_unknown", t_name_and_email_for_0_removed_and_unknown},
    {"name_is_a_view_into_the_state", t_name_is_a_view_into_the_state},
    {"a_full_64_byte_name_has_no_terminator", t_a_full_64_byte_name_has_no_terminator},
    {"count_and_iteration_in_id_order", t_count_and_iteration_in_id_order})
