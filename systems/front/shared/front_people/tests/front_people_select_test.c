#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/shared/front_people/tests/front_people_bench.h"

static const front_people_people *start(void) {
    front_people_bench_open();
    front_people_bench_added(1, "Ana Example", "ana@example.com");
    front_people_bench_added(2, "Old Example", "old@example.com");
    front_people_bench_added(3, "Иван Пример", "");
    front_people_bench_removed(2);
    return front_people_bench_people();
}

static void t_exists_and_active_for_0_removed_and_unknown(ctest_t *test) {
    const front_people_people *people = start();
    CHECK(test, !front_people_exists(people, 0));
    CHECK(test, !front_people_active(people, 0));
    CHECK(test, front_people_exists(people, 1));
    CHECK(test, front_people_active(people, 1));
    CHECK(test, front_people_exists(people, 2));
    CHECK(test, !front_people_active(people, 2));
    CHECK(test, !front_people_exists(people, 4));
    CHECK(test, !front_people_active(people, 4));
    CHECK(test, !front_people_exists(people, UINT32_MAX));
}

static void t_exists_and_active_for_a_null_list(ctest_t *test) {
    CHECK(test, !front_people_exists(NULL, 1));
    CHECK(test, !front_people_active(NULL, 1));
}

static void t_name_and_email_for_0_removed_and_unknown(ctest_t *test) {
    const front_people_people *people = start();
    CHECK(test, front_people_bench_is(front_people_name(people, 2), "Old Example"));
    CHECK(test, front_people_bench_is(front_people_email(people, 2), "old@example.com"));
    CHECK(test, front_people_bench_is(front_people_name(people, 3), "Иван Пример"));
    CHECK_EQ_U64(test, front_people_name(people, 0).len + front_people_email(people, 0).len, 0);
    CHECK_EQ_U64(test, front_people_name(people, 4).len + front_people_email(people, 4).len, 0);
    CHECK_EQ_U64(test, front_people_name(NULL, 1).len + front_people_email(NULL, 1).len, 0);
}

static void t_name_is_a_view_into_the_state(ctest_t *test) {
    const front_people_people *people = start();
    CHECK(test, front_people_name(people, 1).ptr == people->person[0].name);
    CHECK(test, front_people_email(people, 1).ptr == people->person[0].email);
}

static void t_a_full_64_byte_name_has_no_terminator(ctest_t *test) {
    char name[65];
    memset(name, 'n', 64);
    name[64] = 0;
    CHECK(test, front_people_bench_open());
    CHECK_EQ_I64(test, front_people_bench_added(1, name, name), EVTEST_OK);
    CHECK_EQ_U64(test, front_people_name(front_people_bench_people(), 1).len, 64);
    CHECK_EQ_U64(test, front_people_email(front_people_bench_people(), 1).len, 64);
    CHECK(test, memcmp(front_people_name(front_people_bench_people(), 1).ptr, name, 64) == 0);
}

static void t_count_and_iteration_in_id_order(ctest_t *test) {
    static const char *const names[] = {"Ana Example", "Old Example", "Иван Пример"};
    const front_people_people *people = start();
    CHECK_EQ_U64(test, front_people_count(people), 3);
    CHECK_EQ_U64(test, front_people_count(NULL), 0);
    for (uint32_t person = 1; person <= front_people_count(people); person++) {
        CHECK(test, front_people_bench_is(front_people_name(people, person), names[person - 1u]));
    }
}

CTEST_SUITE("front_people_select",
    {"exists_and_active_for_0_removed_and_unknown", t_exists_and_active_for_0_removed_and_unknown},
    {"exists_and_active_for_a_null_list", t_exists_and_active_for_a_null_list},
    {"name_and_email_for_0_removed_and_unknown", t_name_and_email_for_0_removed_and_unknown},
    {"name_is_a_view_into_the_state", t_name_is_a_view_into_the_state},
    {"a_full_64_byte_name_has_no_terminator", t_a_full_64_byte_name_has_no_terminator},
    {"count_and_iteration_in_id_order", t_count_and_iteration_in_id_order})
