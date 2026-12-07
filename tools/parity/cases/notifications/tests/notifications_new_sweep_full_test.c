#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

static void t_sweep_full_cases_pass_the_comparison(ctest_t *test) {
    ntcase_new_check_group(test, "sweep_full");
}

CTEST_SUITE("notifications_new_sweep_full", {"sweep_full_cases_pass_the_comparison", t_sweep_full_cases_pass_the_comparison})
