#include "ctest/ctest.h"
#include "tools/parity/cases/people/tests/people_new_check.h"

static void t_tool_args_cases_pass_the_comparison(ctest_t *test) {
    people_new_check_group(test, "tool_args");
}

CTEST_SUITE("people_new_tool_args", {"tool_args_cases_pass_the_comparison", t_tool_args_cases_pass_the_comparison})
