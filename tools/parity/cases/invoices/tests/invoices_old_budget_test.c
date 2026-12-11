#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_old_check.h"

static void t_budget_cases_match_the_old_golden(ctest_t *test) {
    ivcase_old_check_group(test, "budget");
}

CTEST_SUITE("invoices_old_budget", {"budget_cases_match_the_old_golden", t_budget_cases_match_the_old_golden})
