#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_new_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_new_check_group(test, "refused");
}

CTEST_SUITE("monthend_new_refused", {"the_new_side_equals_the_golden_of_refused", t_group_cases})
