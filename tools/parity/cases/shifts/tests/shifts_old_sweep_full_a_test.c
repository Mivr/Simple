#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_old_check.h"

static void t_sweep_full_a_cases_match_the_old_golden(ctest_t *test) {
    shcase_old_check_group(test, "sweep_full_a");
}

CTEST_SUITE("shifts_old_sweep_full_a", {"sweep_full_a_cases_match_the_old_golden", t_sweep_full_a_cases_match_the_old_golden})
