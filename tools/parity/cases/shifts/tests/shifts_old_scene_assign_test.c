#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_old_check.h"

static void t_scene_assign_cases_match_the_old_golden(ctest_t *test) {
    shcase_old_check_group(test, "scene_assign");
}

CTEST_SUITE("shifts_old_scene_assign", {"scene_assign_cases_match_the_old_golden", t_scene_assign_cases_match_the_old_golden})
