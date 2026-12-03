#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_full_paging_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "full_paging");
}

CTEST_SUITE("reservations_old_full_paging", {"full_paging_cases_match_the_old_golden", t_full_paging_cases_match_the_old_golden})
