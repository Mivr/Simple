#include "ctest/ctest.h"
#include "tools/parity/cases/cash/tests/cscase_new_check.h"

static void t_group_cases(ctest_t *test) {
    cscase_new_check_group(test, "sweep_ledger");
}

CTEST_SUITE("cash_new_sweep_ledger", {"the_new_side_equals_the_golden_of_sweep_ledger", t_group_cases})
