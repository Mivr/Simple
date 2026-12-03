#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static void start(void) {
    (void)people_bench_open();
    (void)people_bench_person("Ana Example", "ana@example.com");
    (void)people_bench_person("Old Example", "old@example.com");
    (void)people_bench_person("Иван Пример", "");
    people_bench_drop(2);
}

static bool answered(uint32_t index, uint32_t person, uint8_t outcome, uint8_t reason) {
    bench_result result = {.person = person, .tool = PEOPLE_TOOL_REMOVE, .outcome = outcome, .reason = reason};
    return people_bench_answered(index, &result, NULL);
}

static void t_remove_emits_removed(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_remove(3, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_REMOVED);
    CHECK(test, answered(1, 3, PEOPLE_OUTCOME_CHANGED, 0));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(people_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_people()->person[2].active, 0);
}

static void t_remove_twice_is_unchanged(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_remove(2, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, answered(0, 2, PEOPLE_OUTCOME_UNCHANGED, 0));
}

static void t_remove_of_an_unknown_person_is_refused(ctest_t *test) {
    bench_rejection rejection = {.person = 4, .request = PEOPLE_REQUEST_REMOVE, .reason = PEOPLE_REJECT_NO_PERSON};
    start();
    CHECK_EQ_I64(test, people_bench_remove(4, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_rejected(0, &rejection));
    CHECK(test, answered(1, 4, PEOPLE_OUTCOME_REFUSED, PEOPLE_REJECT_NO_PERSON));
}

static void t_remove_rejections_in_order(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_remove(0, false), EVTEST_OK);
    CHECK(test, answered(1, 0, PEOPLE_OUTCOME_REFUSED, PEOPLE_REJECT_NO_PERSON));
    CHECK_EQ_I64(test, people_bench_remove(UINT32_MAX, false), EVTEST_OK);
    CHECK(test, answered(1, UINT32_MAX, PEOPLE_OUTCOME_REFUSED, PEOPLE_REJECT_NO_PERSON));
    CHECK_EQ_I64(test, people_bench_remove(129, false), EVTEST_OK);
    CHECK(test, answered(1, 129, PEOPLE_OUTCOME_REFUSED, PEOPLE_REJECT_NO_PERSON));
}

static void t_a_removed_person_is_removed_again_not_refused(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_remove(1, true), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_remove(1, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, answered(0, 1, PEOPLE_OUTCOME_UNCHANGED, 0));
}

CTEST_SUITE("people_remove",
            {"remove_emits_removed", t_remove_emits_removed},
            {"remove_twice_is_unchanged", t_remove_twice_is_unchanged},
            {"remove_of_an_unknown_person_is_refused", t_remove_of_an_unknown_person_is_refused},
            {"remove_rejections_in_order", t_remove_rejections_in_order},
            {"a_removed_person_is_removed_again_not_refused", t_a_removed_person_is_removed_again_not_refused})
