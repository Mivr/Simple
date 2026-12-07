#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_new_check.h"

static void t_products_change_cases_pass_the_comparison(ctest_t *test) {
    pscase_new_check_group(test, "products_change");
}

CTEST_SUITE("pos_new_products_change", {"products_change_new_cases_agree_with_the_golden", t_products_change_cases_pass_the_comparison})
