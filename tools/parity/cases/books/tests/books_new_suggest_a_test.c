#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_suggest_a_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "suggest_a");
}

CTEST_SUITE("books_new_suggest_a", {"suggest_a_cases_pass_the_comparison", t_suggest_a_cases_pass_the_comparison})
