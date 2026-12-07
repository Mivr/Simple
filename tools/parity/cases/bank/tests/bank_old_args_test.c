#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_args_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "args");
}

CTEST_SUITE("bank_old_args", {"args_cases_match_the_old_golden", t_args_cases_match_the_old_golden})
