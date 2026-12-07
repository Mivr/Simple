#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_old_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_old_check_group(test, "sweep_typical");
}

CTEST_SUITE("monthend_old_sweep_typical", {"the_old_side_reproduces_the_golden_of_sweep_typical", t_group_cases})
