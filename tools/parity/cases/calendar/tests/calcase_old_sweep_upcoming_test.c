#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_old_check.h"

static void t_sweep_upcoming_cases_pass_the_comparison(ctest_t *test) {
    calcase_old_check_group(test, "sweep_upcoming");
}

CTEST_SUITE("calcase_old_sweep_upcoming", {"sweep_upcoming_cases_pass_the_comparison", t_sweep_upcoming_cases_pass_the_comparison})
