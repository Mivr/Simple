#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/tests/calcase_new_check.h"

static void t_typical_cases_pass_the_comparison(ctest_t *test) {
    calcase_new_check_group(test, "typical");
}

CTEST_SUITE("calcase_new_typical", {"typical_cases_pass_the_comparison", t_typical_cases_pass_the_comparison})
