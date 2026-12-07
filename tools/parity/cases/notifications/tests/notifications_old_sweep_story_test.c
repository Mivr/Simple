#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_old_check.h"

static void t_sweep_story_cases_match_the_old_golden(ctest_t *test) {
    ntcase_old_check_group(test, "sweep_story");
}

CTEST_SUITE("notifications_old_sweep_story", {"sweep_story_cases_match_the_old_golden", t_sweep_story_cases_match_the_old_golden})
