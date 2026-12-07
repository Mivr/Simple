#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_new_check.h"

static void t_card_paging_cases_pass_the_comparison(ctest_t *test) {
    bkcase_new_check_group(test, "card_paging");
}

CTEST_SUITE("bank_new_card_paging", {"card_paging_cases_pass_the_comparison", t_card_paging_cases_pass_the_comparison})
