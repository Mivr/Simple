#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_smoke_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "smoke");
}

CTEST_SUITE("books_new_smoke", {"smoke_cases_pass_the_comparison", t_smoke_cases_pass_the_comparison})
