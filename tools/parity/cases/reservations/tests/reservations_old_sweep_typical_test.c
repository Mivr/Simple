#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

static void t_sweep_typical_cases_match_the_old_golden(ctest_t *test) {
    rvcase_old_check_group(test, "sweep_typical");
}

CTEST_SUITE("reservations_old_sweep_typical", {"sweep_typical_cases_match_the_old_golden", t_sweep_typical_cases_match_the_old_golden})
