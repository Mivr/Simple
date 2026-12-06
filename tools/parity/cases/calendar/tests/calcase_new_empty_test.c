#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_new_check.h"

static void t_empty_cases_pass_the_comparison(ctest_t *test) {
    calcase_new_check_group(test, "empty");
}

CTEST_SUITE("calcase_new_empty", {"empty_cases_pass_the_comparison", t_empty_cases_pass_the_comparison})
