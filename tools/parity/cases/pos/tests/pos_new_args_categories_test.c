#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_new_check.h"

static void t_args_categories_cases_pass_the_comparison(ctest_t *test) {
    pscase_new_check_group(test, "args_categories");
}

CTEST_SUITE("pos_new_args_categories", {"args_categories_new_cases_agree_with_the_golden", t_args_categories_cases_pass_the_comparison})
