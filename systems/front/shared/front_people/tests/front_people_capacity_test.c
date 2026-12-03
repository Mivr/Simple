#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/shared/front_people/tests/front_people_bench.h"

static front_people_people copy;
static front_people_people again;

static void run_a_mixed_script(void) {
    front_people_bench_open();
    front_people_bench_added(1, "Ana Example", "ana@example.com");
    front_people_bench_added(2, "", "mira@example.com");
    front_people_bench_added(3, "Иван Пример", "");
    front_people_bench_named(2, "Mira Example");
    front_people_bench_email_set(3, "ivan@example.com");
    front_people_bench_email_set(1, "MIRA@example.com");
    front_people_bench_removed(2);
    front_people_bench_named(9, "Ghost Example");
    front_people_bench_added(4, "Mira Again", "mira.again@example.com");
    front_people_bench_email_set(3, "");
    front_people_bench_removed(9);
}

static void t_fill_to_128(ctest_t *test) {
    const front_people_people *people;
    CHECK(test, front_people_bench_open());
    CHECK_EQ_I64(test, front_people_bench_fill(PEOPLE_CAP), EVTEST_OK);
    people = front_people_bench_people();
    CHECK_EQ_U64(test, front_people_count(people), 128);
    CHECK(test, front_people_active(people, 128));
    CHECK(test, front_people_bench_is(front_people_email(people, 128), "staff128@example.com"));
    CHECK(test, front_people_bench_is(front_people_email(people, 1), "staff001@example.com"));
    CHECK_EQ_U64(test, people->n_rejected, 0);
}

static void t_the_129th_person_is_counted_not_applied(ctest_t *test) {
    CHECK(test, front_people_bench_open());
    CHECK_EQ_I64(test, front_people_bench_fill(PEOPLE_CAP), EVTEST_OK);
    copy = *front_people_bench_people();
    CHECK_EQ_I64(test, front_people_bench_added(129, "Late Example", "late@example.com"), EVTEST_OK);
    copy.n_rejected++;
    CHECK_EQ_MEM(test, front_people_bench_people(), sizeof copy, &copy, sizeof copy);
}

static void t_removed_people_still_count(ctest_t *test) {
    CHECK(test, front_people_bench_open());
    CHECK_EQ_I64(test, front_people_bench_fill(PEOPLE_CAP), EVTEST_OK);
    for (uint32_t person = 1; person <= PEOPLE_CAP; person += 2) {
        CHECK_EQ_I64(test, front_people_bench_removed(person), EVTEST_OK);
    }
    CHECK(test, !front_people_active(front_people_bench_people(), 1));
    CHECK(test, front_people_active(front_people_bench_people(), 2));
    CHECK_EQ_U64(test, front_people_count(front_people_bench_people()), 128);
}

static void t_rejected_count_saturates(ctest_t *test) {
    CHECK(test, front_people_bench_open());
    copy = *front_people_bench_people();
    copy.n_rejected = UINT32_MAX - 1u;
    CHECK_EQ_I64(test, evtest_kit_preset(front_people_bench_kit(), "front.people", &copy, sizeof copy), EVTEST_OK);
    CHECK_EQ_I64(test, front_people_bench_removed(8), EVTEST_OK);
    CHECK_EQ_U64(test, front_people_bench_people()->n_rejected, UINT32_MAX);
    CHECK_EQ_I64(test, front_people_bench_named(7, "Ghost Example"), EVTEST_OK);
    CHECK_EQ_I64(test, front_people_bench_removed(7), EVTEST_OK);
    CHECK_EQ_U64(test, front_people_bench_people()->n_rejected, UINT32_MAX);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    run_a_mixed_script();
    copy = *front_people_bench_people();
    CHECK_EQ_U64(test, copy.n_people, 4);
    CHECK_EQ_U64(test, copy.n_rejected, 2);
    CHECK_EQ_I64(test, evtest_kit_refold(front_people_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, front_people_bench_people(), sizeof copy, &copy, sizeof copy);
}

static void t_a_fresh_state_is_all_zero(ctest_t *test) {
    memset(&again, 0, sizeof again);
    run_a_mixed_script();
    CHECK(test, front_people_bench_open());
    CHECK_EQ_MEM(test, front_people_bench_people(), sizeof again, &again, sizeof again);
}

static void t_state_facts_applied_twice_leave_the_same_bytes(ctest_t *test) {
    run_a_mixed_script();
    copy = *front_people_bench_people();
    CHECK_EQ_I64(test, front_people_bench_added(3, "Иван Пример", ""), EVTEST_OK);
    CHECK_EQ_I64(test, front_people_bench_named(1, "Ana Example"), EVTEST_OK);
    CHECK_EQ_I64(test, front_people_bench_email_set(1, "MIRA@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, front_people_bench_removed(2), EVTEST_OK);
    CHECK_EQ_MEM(test, front_people_bench_people(), sizeof copy, &copy, sizeof copy);
}

CTEST_SUITE("front_people_capacity",
    {"fill_to_128", t_fill_to_128},
    {"the_129th_person_is_counted_not_applied", t_the_129th_person_is_counted_not_applied},
    {"removed_people_still_count", t_removed_people_still_count},
    {"rejected_count_saturates", t_rejected_count_saturates},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_fresh_state_is_all_zero", t_a_fresh_state_is_all_zero},
    {"state_facts_applied_twice_leave_the_same_bytes", t_state_facts_applied_twice_leave_the_same_bytes})
