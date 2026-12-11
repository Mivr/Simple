#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_examples_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "examples");
}

CTEST_SUITE("books_new_examples", {"examples_cases_pass_the_comparison", t_examples_cases_pass_the_comparison})
