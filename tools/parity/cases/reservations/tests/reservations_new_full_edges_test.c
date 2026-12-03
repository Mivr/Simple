#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/tests/rvcase_new_check.h"

static void t_full_edges_cases_pass_the_comparison(ctest_t *test) {
    rvcase_new_check_group(test, "full_edges");
}

CTEST_SUITE("reservations_new_full_edges", {"full_edges_cases_pass_the_comparison", t_full_edges_cases_pass_the_comparison})
