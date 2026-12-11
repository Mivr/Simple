#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_statement_a_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "statement_a");
}

CTEST_SUITE("books_new_statement_a", {"statement_a_cases_pass_the_comparison", t_statement_a_cases_pass_the_comparison})
