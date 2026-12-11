#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_old_check.h"

static void t_products_add_cases_pass_the_comparison(ctest_t *test) {
    pscase_old_check_group(test, "products_add");
}

CTEST_SUITE("pos_old_products_add", {"products_add_old_cases_agree_with_the_golden", t_products_add_cases_pass_the_comparison})
