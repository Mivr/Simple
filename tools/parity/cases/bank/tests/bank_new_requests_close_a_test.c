#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_new_check.h"

static void t_requests_close_a_cases_pass_the_comparison(ctest_t *test) {
    bkcase_new_check_group(test, "requests_close_a");
}

CTEST_SUITE("bank_new_requests_close_a", {"requests_close_a_cases_pass_the_comparison", t_requests_close_a_cases_pass_the_comparison})
