#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_old_check.h"

static void t_unmarked_cases_match_the_old_golden(ctest_t *test) {
    mocase_old_check_group(test, "unmarked");
}

CTEST_SUITE("money_old_unmarked", {"unmarked_cases_match_the_old_golden", t_unmarked_cases_match_the_old_golden})
