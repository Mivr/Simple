#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_new_check.h"

static void t_sweep_series_cases_pass_the_comparison(ctest_t *test) {
    calcase_new_check_group(test, "sweep_series");
}

CTEST_SUITE("calcase_new_sweep_series", {"sweep_series_cases_pass_the_comparison", t_sweep_series_cases_pass_the_comparison})
