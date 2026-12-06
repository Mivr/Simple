#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_get_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "get");
}

CTEST_SUITE("feedback_new_get", {"get_cases_pass_the_comparison", t_get_cases_pass_the_comparison})
