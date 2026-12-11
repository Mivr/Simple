#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_new_check.h"

static void t_week_list_cases_pass_the_comparison(ctest_t *test) {
    mocase_new_check_group(test, "week_list");
}

CTEST_SUITE("money_new_week_list", {"week_list_cases_pass_the_comparison", t_week_list_cases_pass_the_comparison})
