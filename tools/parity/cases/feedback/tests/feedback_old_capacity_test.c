#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_old_check.h"

static void t_capacity_cases_match_the_old_golden(ctest_t *test) {
    fbcase_old_check_group(test, "capacity");
}

CTEST_SUITE("feedback_old_capacity", {"capacity_cases_match_the_old_golden", t_capacity_cases_match_the_old_golden})
