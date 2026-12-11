#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_new_check.h"

static void t_running_cases_pass_the_comparison(ctest_t *test) {
    mocase_new_check_group(test, "running");
}

CTEST_SUITE("money_new_running", {"running_cases_pass_the_comparison", t_running_cases_pass_the_comparison})
