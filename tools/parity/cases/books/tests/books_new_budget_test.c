#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_budget_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "budget");
}

CTEST_SUITE("books_new_budget", {"budget_cases_pass_the_comparison", t_budget_cases_pass_the_comparison})
