#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_sweep_empty_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "sweep_empty");
}

CTEST_SUITE("reservations_new_sweep_empty", {"sweep_empty_cases_pass_the_comparison", t_sweep_empty_cases_pass_the_comparison})
