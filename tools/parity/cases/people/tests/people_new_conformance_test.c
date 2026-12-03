#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_new_check.h"

static void t_conformance_cases_pass_the_comparison(ctest_t *test) {
    people_new_check_group(test, "conformance");
}

CTEST_SUITE("people_new_conformance", {"conformance_cases_pass_the_comparison", t_conformance_cases_pass_the_comparison})
