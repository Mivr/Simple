#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_many_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "many");
}

CTEST_SUITE("bank_old_many", {"many_cases_match_the_old_golden", t_many_cases_match_the_old_golden})
