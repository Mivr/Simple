#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_new_check.h"

static void t_args_c_cases_pass_the_comparison(ctest_t *test) {
    bkcase_new_check_group(test, "args_c");
}

CTEST_SUITE("bank_new_args_c", {"args_c_cases_pass_the_comparison", t_args_c_cases_pass_the_comparison})
