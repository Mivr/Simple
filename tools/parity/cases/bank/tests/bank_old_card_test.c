#include "ctest/ctest.h"
#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

static void t_card_cases_match_the_old_golden(ctest_t *test) {
    bkcase_old_check_group(test, "card");
}

CTEST_SUITE("bank_old_card", {"card_cases_match_the_old_golden", t_card_cases_match_the_old_golden})
