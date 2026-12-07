#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_many_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "many");
}

CTEST_SUITE("notifications_new_many", {"many_cases_pass_the_comparison", t_many_cases_pass_the_comparison})
