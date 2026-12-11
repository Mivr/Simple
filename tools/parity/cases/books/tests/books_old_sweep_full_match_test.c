#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_old_check.h"

static void t_sweep_full_match_cases_match_the_old_golden(ctest_t *test) {
    bocase_old_check_group(test, "sweep_full_match");
}

CTEST_SUITE("books_old_sweep_full_match", {"sweep_full_match_cases_match_the_old_golden", t_sweep_full_match_cases_match_the_old_golden})
