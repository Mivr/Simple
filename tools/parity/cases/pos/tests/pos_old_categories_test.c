#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_old_check.h"

static void t_categories_cases_pass_the_comparison(ctest_t *test) {
    pscase_old_check_group(test, "categories");
}

CTEST_SUITE("pos_old_categories", {"categories_old_cases_agree_with_the_golden", t_categories_cases_pass_the_comparison})
