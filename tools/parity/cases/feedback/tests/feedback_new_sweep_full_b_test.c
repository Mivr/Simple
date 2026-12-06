#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_sweep_full_b_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "sweep_full_b");
}

CTEST_SUITE("feedback_new_sweep_full_b", {"sweep_full_b_cases_pass_the_comparison", t_sweep_full_b_cases_pass_the_comparison})
