#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_old_check.h"

static void t_unmatch_b_cases_match_the_old_golden(ctest_t *test) {
    bocase_old_check_group(test, "unmatch_b");
}

CTEST_SUITE("books_old_unmatch_b", {"unmatch_b_cases_match_the_old_golden", t_unmatch_b_cases_match_the_old_golden})
