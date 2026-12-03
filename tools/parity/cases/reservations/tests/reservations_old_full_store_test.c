#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_full_store_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "full_store");
}

CTEST_SUITE("reservations_old_full_store", {"full_store_cases_match_the_old_golden", t_full_store_cases_match_the_old_golden})
