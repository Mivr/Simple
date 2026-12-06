#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_old_check.h"

static void t_empty_cases_match_the_old_golden(ctest_t *test) {
    shcase_old_check_group(test, "empty");
}

CTEST_SUITE("shifts_old_empty", {"empty_cases_match_the_old_golden", t_empty_cases_match_the_old_golden})
