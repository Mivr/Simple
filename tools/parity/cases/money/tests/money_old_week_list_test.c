#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_old_check.h"

static void t_week_list_cases_match_the_old_golden(ctest_t *test) {
    mocase_old_check_group(test, "week_list");
}

CTEST_SUITE("money_old_week_list", {"week_list_cases_match_the_old_golden", t_week_list_cases_match_the_old_golden})
