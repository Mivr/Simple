#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_lines_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "lines");
}

CTEST_SUITE("books_new_lines", {"lines_cases_pass_the_comparison", t_lines_cases_pass_the_comparison})
