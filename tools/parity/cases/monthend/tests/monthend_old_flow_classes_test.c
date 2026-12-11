#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/tests/mecase_old_check.h"

static void t_group_cases(ctest_t *test) {
    mecase_old_check_group(test, "flow_classes");
}

CTEST_SUITE("monthend_old_flow_classes", {"the_old_side_reproduces_the_golden_of_flow_classes", t_group_cases})
