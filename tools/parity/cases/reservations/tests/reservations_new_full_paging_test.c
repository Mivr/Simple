#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_full_paging_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "full_paging");
}

CTEST_SUITE("reservations_new_full_paging", {"full_paging_cases_pass_the_comparison", t_full_paging_cases_pass_the_comparison})
