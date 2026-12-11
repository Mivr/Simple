#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_old_check.h"

static void t_readings_cases_match_the_old_golden(ctest_t *test) {
    ivcase_old_check_group(test, "readings");
}

CTEST_SUITE("invoices_old_readings", {"readings_cases_match_the_old_golden", t_readings_cases_match_the_old_golden})
