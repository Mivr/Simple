#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_pool_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "pool");
}

CTEST_SUITE("reservations_old_pool", {"pool_cases_match_the_old_golden", t_pool_cases_match_the_old_golden})
