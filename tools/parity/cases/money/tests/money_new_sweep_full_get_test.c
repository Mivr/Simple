#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_new_check.h"

static void t_sweep_full_get_cases_pass_the_comparison(ctest_t *test) {
    mocase_new_check_group(test, "sweep_full_get");
}

CTEST_SUITE("money_new_sweep_full_get", {"sweep_full_get_cases_pass_the_comparison", t_sweep_full_get_cases_pass_the_comparison})
