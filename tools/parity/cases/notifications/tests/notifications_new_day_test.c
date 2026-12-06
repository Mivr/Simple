#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_day_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "day");
}

CTEST_SUITE("notifications_new_day", {"a_converted_seed_raises_nothing_new_in_a_day_of_ticks", t_day_cases_pass_the_comparison})
