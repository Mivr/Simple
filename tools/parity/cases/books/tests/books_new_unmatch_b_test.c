#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_unmatch_b_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "unmatch_b");
}

CTEST_SUITE("books_new_unmatch_b", {"unmatch_b_cases_pass_the_comparison", t_unmatch_b_cases_pass_the_comparison})
