#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_empty_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "empty");
}

CTEST_SUITE("invoices_new_empty", {"empty_cases_pass_the_comparison", t_empty_cases_pass_the_comparison})
