#include "ctest/ctest.h"
#include "tools/parity/cases/books/tests/bocase_new_check.h"

static void t_account_cases_pass_the_comparison(ctest_t *test) {
    bocase_new_check_group(test, "account");
}

CTEST_SUITE("books_new_account", {"account_cases_pass_the_comparison", t_account_cases_pass_the_comparison})
