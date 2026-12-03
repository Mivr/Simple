#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_typical_b_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "typical_b");
}

CTEST_SUITE("reservations_old_typical_b", {"typical_b_cases_match_the_old_golden", t_typical_b_cases_match_the_old_golden})
