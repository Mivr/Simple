#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_old_check.h"

static void t_empty_cases_pass_the_comparison(ctest_t *test) {
    pscase_old_check_group(test, "empty");
}

CTEST_SUITE("pos_old_empty", {"empty_old_cases_agree_with_the_golden", t_empty_cases_pass_the_comparison})
