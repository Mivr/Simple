#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_old_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_old_check_group(test, "args");
}

CTEST_SUITE("monthend_old_args", {"the_old_side_reproduces_the_golden_of_args", t_group_cases})
