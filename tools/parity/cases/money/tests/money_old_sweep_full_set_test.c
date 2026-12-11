#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_old_check.h"

static void t_sweep_full_set_cases_match_the_old_golden(ctest_t *test) {
    mocase_old_check_group(test, "sweep_full_set");
}

CTEST_SUITE("money_old_sweep_full_set", {"sweep_full_set_cases_match_the_old_golden", t_sweep_full_set_cases_match_the_old_golden})
