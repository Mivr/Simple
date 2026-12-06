#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_write_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "write");
}

CTEST_SUITE("feedback_new_write", {"write_cases_pass_the_comparison", t_write_cases_pass_the_comparison})
