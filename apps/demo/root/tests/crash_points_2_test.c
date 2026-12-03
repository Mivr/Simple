#include <stdint.h>

#include "apps/demo/root/tests/crash.h"
#include "ctest/ctest.h"

static void t_write_points_6_to_10_give_one_answer_or_none(ctest_t *test) {
    crash_check_range(test, CRASH_POINTS_PER_TARGET * 1 + 1u, CRASH_POINTS_PER_TARGET * 2);
}

CTEST_SUITE("crash_points_2",
            {"write_points_6_to_10_give_one_answer_or_none", t_write_points_6_to_10_give_one_answer_or_none})
