#include "ctest/ctest.h"
#include "tools/parity/cases/money/tests/mocase_old_check.h"

static void t_conformance_cases_match_the_old_golden(ctest_t *test) {
    mocase_old_check_group(test, "conformance");
}

CTEST_SUITE("money_old_conformance", {"conformance_cases_match_the_old_golden", t_conformance_cases_match_the_old_golden})
