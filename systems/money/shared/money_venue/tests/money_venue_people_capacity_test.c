#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_people copy;
static money_venue_people again;

static void run_a_mixed_script(void) {
    money_venue_bench_open();
    money_venue_bench_added(1, "Ana Example", "ana@example.com");
    money_venue_bench_added(2, "", "mira@example.com");
    money_venue_bench_added(3, "Иван Пример", "");
    money_venue_bench_named(2, "Mira Example");
    money_venue_bench_email_set(3, "ivan@example.com");
    money_venue_bench_email_set(1, "MIRA@example.com");
    money_venue_bench_removed(2);
    money_venue_bench_named(9, "Ghost Example");
    money_venue_bench_added(4, "Mira Again", "mira.again@example.com");
    money_venue_bench_email_set(3, "");
    money_venue_bench_removed(9);
}

static void t_fill_to_128(ctest_t *test) {
    const money_venue_venue *people;
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_fill_people(PEOPLE_CAP), EVTEST_OK);
    people = money_venue_bench_state();
    CHECK_EQ_U64(test, money_venue_person_count(people), 128);
    CHECK(test, money_venue_person_active(people, 128));
    CHECK(test, money_venue_bench_is(money_venue_person_email(people, 128), "staff128@example.com"));
    CHECK(test, money_venue_bench_is(money_venue_person_email(people, 1), "staff001@example.com"));
    CHECK_EQ_U64(test, people->people.n_rejected, 0);
}

static void t_the_129th_person_is_counted_not_applied(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_fill_people(PEOPLE_CAP), EVTEST_OK);
    copy = *money_venue_bench_people();
    CHECK_EQ_I64(test, money_venue_bench_added(129, "Late Example", "late@example.com"), EVTEST_OK);
    copy.n_rejected++;
    CHECK_EQ_MEM(test, money_venue_bench_people(), sizeof copy, &copy, sizeof copy);
}

static void t_removed_people_still_count(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_fill_people(PEOPLE_CAP), EVTEST_OK);
    for (uint32_t person = 1; person <= PEOPLE_CAP; person += 2) {
        CHECK_EQ_I64(test, money_venue_bench_removed(person), EVTEST_OK);
    }
    CHECK(test, !money_venue_person_active(money_venue_bench_state(), 1));
    CHECK(test, money_venue_person_active(money_venue_bench_state(), 2));
    CHECK_EQ_U64(test, money_venue_person_count(money_venue_bench_state()), 128);
}

static void t_rejected_count_saturates(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    copy = *money_venue_bench_people();
    copy.n_rejected = UINT32_MAX - 1u;
    CHECK_EQ_I64(test, money_venue_bench_preset_people(&copy), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_removed(8), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, UINT32_MAX);
    CHECK_EQ_I64(test, money_venue_bench_named(7, "Ghost Example"), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_removed(7), EVTEST_OK);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, UINT32_MAX);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    run_a_mixed_script();
    copy = *money_venue_bench_people();
    CHECK_EQ_U64(test, copy.n_people, 4);
    CHECK_EQ_U64(test, copy.n_rejected, 2);
    CHECK_EQ_I64(test, evtest_kit_refold(money_venue_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, money_venue_bench_people(), sizeof copy, &copy, sizeof copy);
}

static void t_a_fresh_state_is_all_zero(ctest_t *test) {
    memset(&again, 0, sizeof again);
    run_a_mixed_script();
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_MEM(test, money_venue_bench_people(), sizeof again, &again, sizeof again);
}

static void t_state_facts_applied_twice_leave_the_same_bytes(ctest_t *test) {
    run_a_mixed_script();
    copy = *money_venue_bench_people();
    CHECK_EQ_I64(test, money_venue_bench_added(3, "Иван Пример", ""), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_named(1, "Ana Example"), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_email_set(1, "MIRA@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_removed(2), EVTEST_OK);
    CHECK_EQ_MEM(test, money_venue_bench_people(), sizeof copy, &copy, sizeof copy);
}

CTEST_SUITE("money_venue_people_capacity",
    {"fill_to_128", t_fill_to_128},
    {"the_129th_person_is_counted_not_applied", t_the_129th_person_is_counted_not_applied},
    {"removed_people_still_count", t_removed_people_still_count},
    {"rejected_count_saturates", t_rejected_count_saturates},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_fresh_state_is_all_zero", t_a_fresh_state_is_all_zero},
    {"state_facts_applied_twice_leave_the_same_bytes", t_state_facts_applied_twice_leave_the_same_bytes})
