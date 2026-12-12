#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum { NARROW_STEPS = 8 };

static hostsim sim;
static evhost_config narrow_host;
static root_config chosen;

static const root_config *served_root(uint16_t group_steps) {
    narrow_host = demo_served_host;
    narrow_host.group_steps = group_steps;
    chosen = (root_config){.host = group_steps > 0 ? &narrow_host : &demo_served_host,
                           .program = "demo",
                           .bindings = demo_served_bindings,
                           .check = demo_served_check,
                           .check_context = NULL,
                           .binding_count = DEMO_SERVED_BINDINGS,
                           .front = DEMO_SERVED_FRONT,
                           .issuer_kind = MCP_SIGNIN_ISSUER,
                           .keys_selector = "signin.keys",
                           .endpoints_selector = "endpoints.table"};
    return &chosen;
}

static bool started(void) {
    return hostsim_start(&sim) == HOSTSIM_RUNNING && hostsim_quiesce(&sim) == HOSTSIM_RUNNING;
}

static uint64_t syncs_of_a_fresh_start(uint16_t group_steps) {
    hostsim_config given = {.root = served_root(group_steps)};
    if (!hostsim_init(&sim, &given) || hostsim_serve_keys(&sim) != 1 || !started()) return 0;
    return simfs_fsyncs(&sim.data_fs);
}

static uint64_t syncs_of_a_restart(void) {
    uint64_t before;
    if (hostsim_stop(&sim) != ROOT_EXIT_OK) return 0;
    before = simfs_fsyncs(&sim.data_fs);
    if (!started()) return 0;
    return simfs_fsyncs(&sim.data_fs) - before;
}

static void t_the_loop_ticks_nothing_itself_only_the_clock_slot_does(ctest_t *test) {
    hostsim_config given = {.root = served_root(0)};
    CHECK(test, hostsim_init(&sim, &given) && hostsim_serve_keys(&sim) == 1 && started());
    CHECK_EQ_U64(test, sim.memory.loop.config.tick_count, 0);
    CHECK(test, sim.memory.loop.drivers[ROOT_SLOT_CLOCK].self == &sim.memory.clock);
    CHECK_EQ_U64(test, sim.memory.clock.config.binding_count, 2);
}

static void t_the_demo_groups_take_one_loop_run_of_64_steps(ctest_t *test) {
    CHECK_EQ_U64(test, demo_served_host.group_steps, 64);
}

static void t_a_fresh_demo_start_makes_14_syncs_and_a_restart_10(ctest_t *test) {
    CHECK_EQ_U64(test, syncs_of_a_fresh_start(0), 14);
    CHECK_EQ_U64(test, syncs_of_a_restart(), 10);
}

static void t_with_8_steps_a_group_the_demo_starts_made_16_and_10(ctest_t *test) {
    CHECK_EQ_U64(test, syncs_of_a_fresh_start(NARROW_STEPS), 16);
    CHECK_EQ_U64(test, syncs_of_a_restart(), 10);
}

static void t_a_restarted_demo_file_replays_the_same(ctest_t *test) {
    evreplay_report report = {.result = EVREPLAY_SAME};
    CHECK(test, syncs_of_a_fresh_start(0) > 0);
    CHECK(test, syncs_of_a_restart() > 0);
    CHECK(test, hostsim_stop(&sim) == ROOT_EXIT_OK);
    CHECK_EQ_I64(test, hostsim_replay(&sim, &report), EVREPLAY_SAME);
}

CTEST_SUITE("served_syncs",
            {"the_loop_ticks_nothing_itself_only_the_clock_slot_does", t_the_loop_ticks_nothing_itself_only_the_clock_slot_does},
            {"the_demo_groups_take_one_loop_run_of_64_steps", t_the_demo_groups_take_one_loop_run_of_64_steps},
            {"a_fresh_demo_start_makes_14_syncs_and_a_restart_10",
             t_a_fresh_demo_start_makes_14_syncs_and_a_restart_10},
            {"with_8_steps_a_group_the_demo_starts_made_16_and_10",
             t_with_8_steps_a_group_the_demo_starts_made_16_and_10},
            {"a_restarted_demo_file_replays_the_same", t_a_restarted_demo_file_replays_the_same})
