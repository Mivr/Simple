#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_new_check.h"

static void t_unmarked_cases_pass_the_comparison(ctest_t *test) {
    mocase_new_check_group(test, "unmarked");
}

CTEST_SUITE("money_new_unmarked", {"unmarked_cases_pass_the_comparison", t_unmarked_cases_pass_the_comparison})
