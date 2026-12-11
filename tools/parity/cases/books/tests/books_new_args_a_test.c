#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_args_a_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "args_a");
}

CTEST_SUITE("books_new_args_a", {"args_a_cases_pass_the_comparison", t_args_a_cases_pass_the_comparison})
