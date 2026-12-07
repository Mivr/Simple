#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_old_check.h"

static void t_day_cases_match_the_old_golden(ctest_t *test) {
    ntcase_old_check_group(test, "day");
}

CTEST_SUITE("notifications_old_day", {"a_converted_seed_raises_nothing_new_in_a_day_of_ticks_old", t_day_cases_match_the_old_golden})
