#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/tests/fbcase_old_check.h"

static void t_list_cases_match_the_old_golden(ctest_t *test) {
    fbcase_old_check_group(test, "list");
}

CTEST_SUITE("feedback_old_list", {"list_cases_match_the_old_golden", t_list_cases_match_the_old_golden})
