#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_old_check.h"

static void t_examples_cases_match_the_old_golden(ctest_t *test) {
    ivcase_old_check_group(test, "examples");
}

CTEST_SUITE("invoices_old_examples", {"examples_cases_match_the_old_golden", t_examples_cases_match_the_old_golden})
