#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_args_b_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "args_b");
}

CTEST_SUITE("books_new_args_b", {"args_b_cases_pass_the_comparison", t_args_b_cases_pass_the_comparison})
