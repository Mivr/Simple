#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_new_check.h"

static void t_sweep_full_e_cases_pass_the_comparison(ctest_t *test) {
    shcase_new_check_group(test, "sweep_full_e");
}

CTEST_SUITE("shifts_new_sweep_full_e", {"sweep_full_e_cases_pass_the_comparison", t_sweep_full_e_cases_pass_the_comparison})
