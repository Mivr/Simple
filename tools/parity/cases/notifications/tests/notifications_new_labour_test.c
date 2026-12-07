#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_labour_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "labour");
}

CTEST_SUITE("notifications_new_labour", {"a_labour_finding_raised_in_venue_is_listed_by_front", t_labour_cases_pass_the_comparison})
