#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_old_check.h"

static void t_bad_cases_pass_the_comparison(ctest_t *test) {
    calcase_old_check_group(test, "bad");
}

CTEST_SUITE("calcase_old_bad", {"bad_cases_pass_the_comparison", t_bad_cases_pass_the_comparison})
