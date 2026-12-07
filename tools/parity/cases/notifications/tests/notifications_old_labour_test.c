#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_old_check.h"

static void t_labour_cases_match_the_old_golden(ctest_t *test) {
    ntcase_old_check_group(test, "labour");
}

CTEST_SUITE("notifications_old_labour", {"a_labour_finding_raised_in_venue_is_listed_by_front_old", t_labour_cases_match_the_old_golden})
