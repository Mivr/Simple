#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_old_check.h"

static void t_sweep_update_cases_match_the_old_golden(ctest_t *test) {
    people_old_check_group(test, "sweep_update");
}

CTEST_SUITE("people_old_sweep_update", {"sweep_update_cases_match_the_old_golden", t_sweep_update_cases_match_the_old_golden})
