#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_new_check.h"

static void t_wallet_cases_pass_the_comparison(ctest_t *test) {
    bkcase_new_check_group(test, "wallet");
}

CTEST_SUITE("bank_new_wallet", {"wallet_cases_pass_the_comparison", t_wallet_cases_pass_the_comparison})
