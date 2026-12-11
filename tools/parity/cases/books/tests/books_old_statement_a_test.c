#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_old_check.h"

static void t_statement_a_cases_match_the_old_golden(ctest_t *test) {
    bocase_old_check_group(test, "statement_a");
}

CTEST_SUITE("books_old_statement_a", {"statement_a_cases_match_the_old_golden", t_statement_a_cases_match_the_old_golden})
