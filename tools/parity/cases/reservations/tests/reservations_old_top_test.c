#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_top_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "top");
}

CTEST_SUITE("reservations_old_top", {"top_cases_match_the_old_golden", t_top_cases_match_the_old_golden})
