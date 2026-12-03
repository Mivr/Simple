#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"

static const char ADD_FIRST[] = "\"counter\":7,\"amount\":2";
static const char ADD_SECOND[] = "\"counter\":7,\"amount\":3";

static void hold_two(ctest_t *test, uint32_t *first, uint32_t *second) {
    hostsim_room(&kit_sim, kit_sim.memory.push_mark - 1u);
    CHECK_EQ_I64(test, hostsim_turn(&kit_sim), HOSTSIM_RUNNING);
    *first = kit_tool(hostsim_now(&kit_sim), "add", ADD_FIRST);
    *second = kit_tool(hostsim_now(&kit_sim) + 500u, "add", ADD_SECOND);
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, 5000), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, kit_said("demo: low disk space: "), 1);
    CHECK_EQ_U64(test, hostsim_answer_of(&kit_sim, *first).len, 0);
    CHECK_EQ_U64(test, hostsim_answer_of(&kit_sim, *second).len, 0);
    CHECK_EQ_I64(test, kit_total(7), 0);
}

static void t_low_space_takes_no_request_and_loses_none(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, kit_serving(&demo_root_config));
    hold_two(test, &first, &second);
    hostsim_room_back(&kit_sim);
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, kit_said("demo: disk space recovered"), 1);
    CHECK(test, kit_tool_answered(first, "add", ADD_FIRST, "Counter 7 is now 2 (changed by 2).\n"));
    CHECK(test, kit_tool_answered(second, "add", ADD_SECOND, "Counter 7 is now 5 (changed by 3).\n"));
    CHECK(test, hostsim_client_of(&kit_sim, first)->closed_ms <= hostsim_client_of(&kit_sim, second)->closed_ms);
    CHECK_EQ_I64(test, kit_total(7), 5);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("space", {"low_space_takes_no_request_and_loses_none", t_low_space_takes_no_request_and_loses_none})
