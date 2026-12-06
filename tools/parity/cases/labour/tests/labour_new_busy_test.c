#include "ctest/ctest.h"
#include "tools/parity/cases/labour/tests/lbcase_new_check.h"

static void t_busy_cases_pass_the_comparison(ctest_t *test) {
    lbcase_new_check_group(test, "busy");
}

CTEST_SUITE("labour_new_busy", {"busy_cases_pass_the_comparison", t_busy_cases_pass_the_comparison})
