#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_new_check.h"

static void t_reads_cases_pass_the_comparison(ctest_t *test) {
    pscase_new_check_group(test, "reads");
}

CTEST_SUITE("pos_new_reads", {"reads_new_cases_agree_with_the_golden", t_reads_cases_pass_the_comparison})
