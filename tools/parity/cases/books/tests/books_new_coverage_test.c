#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_coverage_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "coverage");
}

CTEST_SUITE("books_new_coverage", {"coverage_cases_pass_the_comparison", t_coverage_cases_pass_the_comparison})
