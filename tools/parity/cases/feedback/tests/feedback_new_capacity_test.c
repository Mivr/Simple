#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_capacity_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "capacity");
}

CTEST_SUITE("feedback_new_capacity", {"capacity_cases_pass_the_comparison", t_capacity_cases_pass_the_comparison})
