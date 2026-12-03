#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_top_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "top");
}

CTEST_SUITE("reservations_new_top", {"top_cases_pass_the_comparison", t_top_cases_pass_the_comparison})
