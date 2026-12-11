#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_old_check.h"

static void t_match_args_cases_match_the_old_golden(ctest_t *test) {
    bocase_old_check_group(test, "match_args");
}

CTEST_SUITE("books_old_match_args", {"match_args_cases_match_the_old_golden", t_match_args_cases_match_the_old_golden})
