#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_full_args_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "full_args");
}

CTEST_SUITE("reservations_old_full_args", {"full_args_cases_match_the_old_golden", t_full_args_cases_match_the_old_golden})
