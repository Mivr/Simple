#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_new_check.h"

static void t_sweep_typical_cases_pass_the_comparison(ctest_t *test) {
    bkcase_new_check_group(test, "sweep_typical");
}

CTEST_SUITE("bank_new_sweep_typical", {"sweep_typical_cases_pass_the_comparison", t_sweep_typical_cases_pass_the_comparison})
