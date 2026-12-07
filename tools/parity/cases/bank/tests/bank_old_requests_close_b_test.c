#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_requests_close_b_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "requests_close_b");
}

CTEST_SUITE("bank_old_requests_close_b", {"requests_close_b_cases_match_the_old_golden", t_requests_close_b_cases_match_the_old_golden})
