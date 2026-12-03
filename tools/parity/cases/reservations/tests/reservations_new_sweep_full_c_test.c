#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_sweep_full_c_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "sweep_full_c");
}

CTEST_SUITE("reservations_new_sweep_full_c", {"sweep_full_c_cases_pass_the_comparison", t_sweep_full_c_cases_pass_the_comparison})
