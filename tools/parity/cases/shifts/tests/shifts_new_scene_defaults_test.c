#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/tests/shcase_new_check.h"

static void t_scene_defaults_cases_pass_the_comparison(ctest_t *test) {
    shcase_new_check_group(test, "scene_defaults");
}

CTEST_SUITE("shifts_new_scene_defaults", {"scene_defaults_cases_pass_the_comparison", t_scene_defaults_cases_pass_the_comparison})
