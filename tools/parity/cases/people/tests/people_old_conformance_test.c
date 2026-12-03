#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_old_check.h"

static void t_conformance_cases_match_the_old_golden(ctest_t *test) {
    people_old_check_group(test, "conformance");
}

CTEST_SUITE("people_old_conformance", {"conformance_cases_match_the_old_golden", t_conformance_cases_match_the_old_golden})
