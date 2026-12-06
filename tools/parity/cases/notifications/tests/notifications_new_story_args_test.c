#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_story_args_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "story_args");
}

CTEST_SUITE("notifications_new_story_args", {"story_args_cases_pass_the_comparison", t_story_args_cases_pass_the_comparison})
