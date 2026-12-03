#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_pool_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "pool");
}

CTEST_SUITE("reservations_new_pool", {"pool_cases_pass_the_comparison", t_pool_cases_pass_the_comparison})
