#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_status_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "status");
}

CTEST_SUITE("feedback_new_status", {"status_cases_pass_the_comparison", t_status_cases_pass_the_comparison})
