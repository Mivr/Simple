#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_new_check.h"

static void t_series_cases_pass_the_comparison(ctest_t *test) {
    calcase_new_check_group(test, "series");
}

CTEST_SUITE("calcase_new_series", {"series_cases_pass_the_comparison", t_series_cases_pass_the_comparison})
