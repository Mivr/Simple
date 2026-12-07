#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_old_check.h"

static void t_held_cases_match_the_old_golden(ctest_t *test) {
    ntcase_old_check_group(test, "held");
}

CTEST_SUITE("notifications_old_held", {"held_cases_match_the_old_golden", t_held_cases_match_the_old_golden})
