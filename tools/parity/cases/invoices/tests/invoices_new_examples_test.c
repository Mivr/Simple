#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_examples_cases_pass_the_comparison(ctest_t *test) {
    ivcase_new_check_group(test, "examples");
}

CTEST_SUITE("invoices_new_examples", {"examples_cases_pass_the_comparison", t_examples_cases_pass_the_comparison})
