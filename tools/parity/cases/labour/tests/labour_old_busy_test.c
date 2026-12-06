#include "ctest/ctest.h"
#include "tools/parity/cases/labour/tests/lbcase_old_check.h"

static void t_busy_cases_match_the_old_golden(ctest_t *test) {
    lbcase_old_check_group(test, "busy");
}

CTEST_SUITE("labour_old_busy", {"busy_cases_match_the_old_golden", t_busy_cases_match_the_old_golden})
