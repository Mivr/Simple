#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_new_check.h"

static void t_sweep_update_cases_pass_the_comparison(ctest_t *test) {
    people_new_check_group(test, "sweep_update");
}

CTEST_SUITE("people_new_sweep_update", {"sweep_update_cases_pass_the_comparison", t_sweep_update_cases_pass_the_comparison})
