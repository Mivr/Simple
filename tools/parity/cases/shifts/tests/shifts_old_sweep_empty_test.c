#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_old_check.h"

static void t_sweep_empty_cases_match_the_old_golden(ctest_t *test) {
    shcase_old_check_group(test, "sweep_empty");
}

CTEST_SUITE("shifts_old_sweep_empty", {"sweep_empty_cases_match_the_old_golden", t_sweep_empty_cases_match_the_old_golden})
