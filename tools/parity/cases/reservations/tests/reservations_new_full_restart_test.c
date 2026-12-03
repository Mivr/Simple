#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_full_restart_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "full_restart");
}

CTEST_SUITE("reservations_new_full_restart", {"full_restart_cases_pass_the_comparison", t_full_restart_cases_pass_the_comparison})
