#include "ctest/ctest.h"
#include "tools/parity/cases/labour/tests/lbcase_old_check.h"

static void t_held_cases_match_the_old_golden(ctest_t *test) {
    lbcase_old_check_group(test, "held");
}

CTEST_SUITE("labour_old_held", {"held_cases_match_the_old_golden", t_held_cases_match_the_old_golden})
