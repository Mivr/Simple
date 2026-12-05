#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/src/planner_part.h"
#include "systems/money/books/planner/tests/planner_world.h"

static void t_the_money_system_with_the_planner_is_wired(ctest_t *test) {
    evwire_report report;
    (void)scene_open();
    evplan_rc built = scene_built(&report);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), evwire_finding_name(EVWIRE_OK));
    CHECK_EQ_STR(test, evplan_result_name(built), "ok");
}

CTEST_SUITE("planner_module", {"the_money_system_with_the_planner_is_wired", t_the_money_system_with_the_planner_is_wired})
