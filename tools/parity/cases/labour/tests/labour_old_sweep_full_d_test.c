#include "ctest/ctest.h"
#include "tools/parity/cases/labour/tests/lbcase_old_check.h"

static void t_sweep_full_d_cases_match_the_old_golden(ctest_t *test) {
    lbcase_old_check_group(test, "sweep_full_d");
}

CTEST_SUITE("labour_old_sweep_full_d", {"sweep_full_d_cases_match_the_old_golden", t_sweep_full_d_cases_match_the_old_golden})
