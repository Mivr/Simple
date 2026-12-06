#include "ctest/ctest.h"
#include "tools/parity/cases/labour/tests/lbcase_new_check.h"

static void t_scene_report_cases_pass_the_comparison(ctest_t *test) {
    lbcase_new_check_group(test, "scene_report");
}

CTEST_SUITE("labour_new_scene_report", {"scene_report_cases_pass_the_comparison", t_scene_report_cases_pass_the_comparison})
