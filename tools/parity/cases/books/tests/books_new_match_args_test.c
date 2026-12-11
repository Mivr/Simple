#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_match_args_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "match_args");
}

CTEST_SUITE("books_new_match_args", {"match_args_cases_pass_the_comparison", t_match_args_cases_pass_the_comparison})
