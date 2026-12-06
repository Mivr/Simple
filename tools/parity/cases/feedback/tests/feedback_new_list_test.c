#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_new_check.h"

static void t_list_cases_pass_the_comparison(ctest_t *test) {
    fbcase_new_check_group(test, "list");
}

CTEST_SUITE("feedback_new_list", {"list_cases_pass_the_comparison", t_list_cases_pass_the_comparison})
