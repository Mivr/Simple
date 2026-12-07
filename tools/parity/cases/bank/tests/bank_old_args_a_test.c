#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_args_a_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "args_a");
}

CTEST_SUITE("bank_old_args_a", {"args_a_cases_match_the_old_golden", t_args_a_cases_match_the_old_golden})
