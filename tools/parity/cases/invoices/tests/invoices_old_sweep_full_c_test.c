#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_old_check.h"

static void t_sweep_full_c_cases_match_the_old_golden(ctest_t *test) {
    ivcase_old_check_group(test, "sweep_full_c");
}

CTEST_SUITE("invoices_old_sweep_full_c", {"sweep_full_c_cases_match_the_old_golden", t_sweep_full_c_cases_match_the_old_golden})
