#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_old_check.h"

static void t_tools_cases_pass_the_comparison(ctest_t *test) {
    pscase_old_check_group(test, "tools");
}

CTEST_SUITE("pos_old_tools", {"tools_old_cases_agree_with_the_golden", t_tools_cases_pass_the_comparison})
