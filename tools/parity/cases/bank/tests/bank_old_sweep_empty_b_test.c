#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_sweep_empty_b_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "sweep_empty_b");
}

CTEST_SUITE("bank_old_sweep_empty_b", {"sweep_empty_b_cases_match_the_old_golden", t_sweep_empty_b_cases_match_the_old_golden})
