#include <stdint.h>

#include "apps/demo/root/tests/crash.h"
#include "ctest/ctest.h"

static void t_a_counter_add_has_28_write_points(ctest_t *test) {
    CHECK_EQ_U64(test, crash_points_of_a_call(), CRASH_POINTS);
}

static void t_write_points_1_to_3_give_one_answer_or_none(ctest_t *test) {
    crash_check_range(test, CRASH_POINTS_PER_TARGET * 0 + 1u, CRASH_POINTS_PER_TARGET * 1);
}

CTEST_SUITE("crash_points_1",
            {"a_counter_add_has_28_write_points", t_a_counter_add_has_28_write_points},
            {"write_points_1_to_3_give_one_answer_or_none", t_write_points_1_to_3_give_one_answer_or_none})
