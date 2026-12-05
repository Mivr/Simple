#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

static const char ADD_ARGUMENTS[] = "\"action\":\"add\",\"name\":\"Pat Example\",\"email\":\"pat@example.org\"";
static const char LIST_ARGUMENTS[] = "\"action\":\"list\"";

static bool answered_with(uint32_t client, const char *text) {
    return kit_status_of(client) == 200 && kit_answer_has(client, text);
}

static void t_serves_people_over_mcp_in_simulation(ctest_t *test) {
    evreplay_report report;
    uint32_t first;
    uint32_t added;
    uint32_t second;
    memset(&report, 0, sizeof report);
    CHECK(test, kit_serving());
    CHECK(test, kit_declared());
    first = kit_tool(hostsim_now(&kit_sim), "people", LIST_ARGUMENTS);
    CHECK(test, kit_quiet());
    CHECK(test, answered_with(first, "caller01@example.org"));
    added = kit_tool(hostsim_now(&kit_sim), "people", ADD_ARGUMENTS);
    CHECK(test, kit_quiet());
    CHECK(test, answered_with(added, "pat@example.org"));
    second = kit_tool(hostsim_now(&kit_sim), "people", LIST_ARGUMENTS);
    CHECK(test, kit_quiet());
    CHECK(test, answered_with(second, "Pat Example"));
    CHECK(test, answered_with(second, "caller01@example.org"));
    CHECK_EQ_I64(test, hostsim_stop(&kit_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, hostsim_replay(&kit_sim, &report), EVREPLAY_SAME);
}

CTEST_SUITE("clubd_people", {"serves_people_over_mcp_in_simulation", t_serves_people_over_mcp_in_simulation})
