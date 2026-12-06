#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_old_check.h"

static void t_series_cases_pass_the_comparison(ctest_t *test) {
    calcase_old_check_group(test, "series");
}

CTEST_SUITE("calcase_old_series", {"series_cases_pass_the_comparison", t_series_cases_pass_the_comparison})
