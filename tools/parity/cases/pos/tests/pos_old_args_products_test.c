#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_old_check.h"

static void t_args_products_cases_pass_the_comparison(ctest_t *test) {
    pscase_old_check_group(test, "args_products");
}

CTEST_SUITE("pos_old_args_products", {"args_products_old_cases_agree_with_the_golden", t_args_products_cases_pass_the_comparison})
