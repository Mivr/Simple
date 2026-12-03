#include <stdint.h>

#include "apps/demo/root/tests/crash.h"
#include "ctest/ctest.h"

static void t_write_points_11_to_15_give_one_answer_or_none(ctest_t *test) {
    crash_check_range(test, CRASH_POINTS_PER_TARGET * 2 + 1u, CRASH_POINTS_PER_TARGET * 3);
}

CTEST_SUITE("crash_points_3",
            {"write_points_11_to_15_give_one_answer_or_none", t_write_points_11_to_15_give_one_answer_or_none})
