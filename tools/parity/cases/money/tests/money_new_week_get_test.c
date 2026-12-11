#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_new_check.h"

static void t_week_get_cases_pass_the_comparison(ctest_t *test) {
    mocase_new_check_group(test, "week_get");
}

CTEST_SUITE("money_new_week_get", {"week_get_cases_pass_the_comparison", t_week_get_cases_pass_the_comparison})
