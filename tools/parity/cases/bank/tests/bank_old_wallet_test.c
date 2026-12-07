#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_wallet_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "wallet");
}

CTEST_SUITE("bank_old_wallet", {"wallet_cases_match_the_old_golden", t_wallet_cases_match_the_old_golden})
