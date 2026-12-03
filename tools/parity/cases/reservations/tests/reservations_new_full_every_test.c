#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_full_every_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "full_every");
}

CTEST_SUITE("reservations_new_full_every", {"full_every_cases_pass_the_comparison", t_full_every_cases_pass_the_comparison})
