#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_typical_b_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "typical_b");
}

CTEST_SUITE("reservations_new_typical_b", {"typical_b_cases_pass_the_comparison", t_typical_b_cases_pass_the_comparison})
