#include "ctest/ctest.h"
#include "tools/parity/cases/pos/tests/pscase_old_check.h"

static void t_sweep_typical_cases_pass_the_comparison(ctest_t *test) {
    pscase_old_check_group(test, "sweep_typical");
}

CTEST_SUITE("pos_old_sweep_typical", {"sweep_typical_old_cases_agree_with_the_golden", t_sweep_typical_cases_pass_the_comparison})
