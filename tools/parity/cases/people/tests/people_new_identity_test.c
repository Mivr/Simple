#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_new_check.h"

static void t_identity_cases_pass_the_comparison(ctest_t *test) {
    people_new_check_group(test, "identity");
}

CTEST_SUITE("people_new_identity", {"identity_cases_pass_the_comparison", t_identity_cases_pass_the_comparison})
