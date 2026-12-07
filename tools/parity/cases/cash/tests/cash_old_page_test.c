#include "ctest/ctest.h"
#include "tools/parity/cases/cash/tests/cscase_old_check.h"

static void t_group_cases(ctest_t *test) {
    cscase_old_check_group(test, "page");
}

CTEST_SUITE("cash_old_page", {"the_old_side_reproduces_the_golden_of_page", t_group_cases})
