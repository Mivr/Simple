#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_old_check.h"

static void t_scene_views_cases_match_the_old_golden(ctest_t *test) {
    shcase_old_check_group(test, "scene_views");
}

CTEST_SUITE("shifts_old_scene_views", {"scene_views_cases_match_the_old_golden", t_scene_views_cases_match_the_old_golden})
