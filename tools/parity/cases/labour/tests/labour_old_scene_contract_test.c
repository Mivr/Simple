#include "ctest/ctest.h"
#include "tools/parity/cases/labour/tests/lbcase_old_check.h"

static void t_scene_contract_cases_match_the_old_golden(ctest_t *test) {
    lbcase_old_check_group(test, "scene_contract");
}

CTEST_SUITE("labour_old_scene_contract", {"scene_contract_cases_match_the_old_golden", t_scene_contract_cases_match_the_old_golden})
