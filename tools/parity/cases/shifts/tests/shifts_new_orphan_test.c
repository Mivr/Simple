#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_new_check.h"

static void t_orphan_cases_pass_the_comparison(ctest_t *test) {
    shcase_new_check_group(test, "orphan");
}

CTEST_SUITE("shifts_new_orphan", {"orphan_cases_pass_the_comparison", t_orphan_cases_pass_the_comparison})
