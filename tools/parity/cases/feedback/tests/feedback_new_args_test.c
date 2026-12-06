#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_args_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "args");
}

CTEST_SUITE("feedback_new_args", {"args_cases_pass_the_comparison", t_args_cases_pass_the_comparison})
