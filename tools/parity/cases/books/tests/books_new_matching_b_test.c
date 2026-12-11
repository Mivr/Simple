#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_matching_b_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "matching_b");
}

CTEST_SUITE("books_new_matching_b", {"matching_b_cases_pass_the_comparison", t_matching_b_cases_pass_the_comparison})
