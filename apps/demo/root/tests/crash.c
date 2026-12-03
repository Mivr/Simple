#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/crash.h"
#include "apps/demo/root/tests/kit.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = KIT_FRONT + 1, AMOUNT = 5 };

static const char ADD[] = "\"counter\":3,\"amount\":5";
static const char ADDED[] = "Counter 3 is now 5 (changed by 5).\n";

uint64_t crash_points_of_a_call(void) {
    uint64_t before;
    if (!kit_serving(&demo_root_config)) return 0;
    before = simfs_steps(&kit_sim.data_fs);
    if (kit_tool(hostsim_now(&kit_sim), "add", ADD) == 0 || !kit_quiet()) return 0;
    return simfs_steps(&kit_sim.data_fs) - before;
}

static int crash_at(uint64_t point, uint32_t *client) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = point};
    int code;
    if (!kit_serving(&demo_root_config) || !hostsim_fault(&kit_sim, HOSTSIM_PLACE_DATA, &fault)) return -100;
    *client = kit_tool(hostsim_now(&kit_sim), "add", ADD);
    code = hostsim_quiesce(&kit_sim);
    if (code == HOSTSIM_CRASHED) code = hostsim_start(&kit_sim);
    if (code == HOSTSIM_RUNNING) code = hostsim_quiesce(&kit_sim);
    return code;
}

static bool answered_once_or_never(uint32_t client) {
    if (!hostsim_settled(&kit_sim, client)) return false;
    if (hostsim_answer_of(&kit_sim, client).len == 0) return true;
    return kit_tool_answered(client, "add", ADD, ADDED);
}

static void check_effects(ctest_t *test) {
    int64_t total = kit_total(3);
    CHECK(test, total == 0 || total == AMOUNT);
    CHECK(test, kit_members() != NULL && kit_members()->count <= 1);
    CHECK(test, hostsim_rule_used(&kit_sim, 1) <= kit_sim.starts);
}

void crash_check_point(ctest_t *test, uint64_t point) {
    uint32_t client = 0;
    CHECK_EQ_I64(test, crash_at(point, &client), HOSTSIM_RUNNING);
    CHECK(test, answered_once_or_never(client));
    check_effects(test);
    CHECK(test, kit_stopped());
    CHECK(test, kit_kinds_in_file(FRONT_NUMBER, MCP_HTTP_RECEIVED) <= 1);
    CHECK(test, kit_kinds_in_file(FRONT_NUMBER, MCP_HTTP_SEND) <= 1);
    CHECK(test, kit_replays_same());
}

void crash_check_range(ctest_t *test, uint64_t from, uint64_t last) {
    uint64_t points = crash_points_of_a_call();
    CHECK(test, points >= from);
    for (uint64_t point = from; point <= last && point <= points; point++) crash_check_point(test, point);
}
