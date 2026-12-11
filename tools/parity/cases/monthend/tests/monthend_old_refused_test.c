#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_old_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_old_check_group(test, "refused");
}

CTEST_SUITE("monthend_old_refused", {"the_old_side_reproduces_the_golden_of_refused", t_group_cases})
