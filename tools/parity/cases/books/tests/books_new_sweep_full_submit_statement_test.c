#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_sweep_full_submit_statement_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "sweep_full_submit_statement");
}

CTEST_SUITE("books_new_sweep_full_submit_statement", {"sweep_full_submit_statement_cases_pass_the_comparison", t_sweep_full_submit_statement_cases_pass_the_comparison})
