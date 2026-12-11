#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_budget_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "budget");
}

CTEST_SUITE("invoices_new_budget", {"budget_cases_pass_the_comparison", t_budget_cases_pass_the_comparison})
