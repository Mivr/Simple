#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_sweep_full_e_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "sweep_full_e");
}

CTEST_SUITE("invoices_new_sweep_full_e", {"sweep_full_e_cases_pass_the_comparison", t_sweep_full_e_cases_pass_the_comparison})
