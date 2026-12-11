#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_args_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "args");
}

CTEST_SUITE("invoices_new_args", {"args_cases_pass_the_comparison", t_args_cases_pass_the_comparison})
