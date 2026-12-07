#include "ctest/ctest.h"
#include "tools/parity/cases/cash/tests/cscase_old_check.h"

static void t_group_cases(ctest_t *test) {
    cscase_old_check_group(test, "sweep_full_entries");
}

CTEST_SUITE("cash_old_sweep_full_entries", {"the_old_side_reproduces_the_golden_of_sweep_full_entries", t_group_cases})
