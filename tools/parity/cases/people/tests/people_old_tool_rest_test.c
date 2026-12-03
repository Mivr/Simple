#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_old_check.h"

static void t_tool_rest_cases_match_the_old_golden(ctest_t *test) {
    people_old_check_group(test, "tool_rest");
}

CTEST_SUITE("people_old_tool_rest", {"tool_rest_cases_match_the_old_golden", t_tool_rest_cases_match_the_old_golden})
