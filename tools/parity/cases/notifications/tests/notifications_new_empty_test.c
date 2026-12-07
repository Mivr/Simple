#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_empty_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "empty");
}

CTEST_SUITE("notifications_new_empty", {"empty_cases_pass_the_comparison", t_empty_cases_pass_the_comparison})
