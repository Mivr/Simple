#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_new_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_new_check_group(test, "args");
}

CTEST_SUITE("monthend_new_args", {"the_new_side_equals_the_golden_of_args", t_group_cases})
