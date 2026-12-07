#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_old_check.h"

static void t_story_lists_cases_match_the_old_golden(ctest_t *test) {
    ntcase_old_check_group(test, "story_lists");
}

CTEST_SUITE("notifications_old_story_lists", {"story_lists_cases_match_the_old_golden", t_story_lists_cases_match_the_old_golden})
