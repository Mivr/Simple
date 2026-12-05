#include <stdint.h>

#include "apps/demo/root/tests/crash.h"
#include "ctest/ctest.h"

static void t_write_points_19_to_21_give_one_answer_or_none(ctest_t *test) {
    crash_check_range(test, CRASH_POINTS_PER_TARGET * 6 + 1u, CRASH_POINTS_PER_TARGET * 7);
}

CTEST_SUITE("crash_points_7",
            {"write_points_19_to_21_give_one_answer_or_none", t_write_points_19_to_21_give_one_answer_or_none})
