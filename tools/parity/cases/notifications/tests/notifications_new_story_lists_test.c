#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_story_lists_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "story_lists");
}

CTEST_SUITE("notifications_new_story_lists", {"story_lists_cases_pass_the_comparison", t_story_lists_cases_pass_the_comparison})
