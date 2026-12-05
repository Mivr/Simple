#include <stdint.h>

#include "apps/demo/root/tests/crash.h"
#include "ctest/ctest.h"

static void t_write_points_22_to_the_last_give_one_answer_or_none(ctest_t *test) {
    crash_check_range(test, CRASH_POINTS_PER_TARGET * 7 + 1u, UINT64_MAX);
}

CTEST_SUITE("crash_points_8",
            {"write_points_22_to_the_last_give_one_answer_or_none", t_write_points_22_to_the_last_give_one_answer_or_none})
