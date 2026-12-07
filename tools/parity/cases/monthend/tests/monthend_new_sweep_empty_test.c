#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_new_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_new_check_group(test, "sweep_empty");
}

CTEST_SUITE("monthend_new_sweep_empty", {"the_new_side_equals_the_golden_of_sweep_empty", t_group_cases})
