#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/served_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/root/tests/clockbind.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/rt/evreplay/evreplay.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static bool bound(uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < DEMO_SERVED_BINDINGS; index++) {
        if (demo_served_bindings[index].system == system && demo_served_bindings[index].kind == kind) return true;
    }
    return false;
}

static void t_every_outlet_has_a_binding(ctest_t *test) {
    for (uint16_t system = 0; system < demo_served_application.system_count; system++) {
        const ev_system *declared = demo_served_application.systems[system];
        for (uint16_t outlet = 0; outlet < declared->outlet_count; outlet++) {
            CHECK(test, bound(system, declared->outlets[outlet].kind));
        }
    }
}

static void t_every_binding_fits_the_root(ctest_t *test) {
    for (uint16_t index = 0; index < DEMO_SERVED_BINDINGS; index++) {
        CHECK(test, served_binding_fits(&demo_served_bindings[index]));
    }
}

static void t_a_binding_to_the_wrong_driver_does_not_fit(ctest_t *test) {
    root_binding binding = demo_served_bindings[3];
    binding.driver = ROOT_DRIVER_SOCKET;
    CHECK(test, !served_binding_fits(&binding));
    binding = demo_served_bindings[7];
    binding.kind = DESK_ANSWER + 1;
    CHECK(test, !served_binding_fits(&binding));
    binding = demo_served_bindings[0];
    binding.driver = ROOT_DRIVER_DROP;
    CHECK(test, !served_binding_fits(&binding));
}

static void t_only_the_kiosk_answer_is_dropped(ctest_t *test) {
    uint16_t dropped = 0;
    for (uint16_t index = 0; index < DEMO_SERVED_BINDINGS; index++) {
        if (demo_served_bindings[index].driver != ROOT_DRIVER_DROP) continue;
        dropped++;
        CHECK_EQ_U64(test, demo_served_bindings[index].system, DEMO_SERVED_KIOSK);
        CHECK_EQ_U64(test, demo_served_bindings[index].kind, DESK_ANSWER);
    }
    CHECK_EQ_U64(test, dropped, 1);
}

static void t_the_https_binding_names_fronts_answer(ctest_t *test) {
    const root_binding *binding = &demo_served_bindings[4];
    CHECK_EQ_U64(test, binding->driver, ROOT_DRIVER_HTTPS);
    CHECK_EQ_U64(test, binding->kind, MCP_OUTCALL_REQUEST);
    CHECK_EQ_U64(test, binding->reply, MCP_OUTCALL_ANSWERED);
}

static void t_both_tick_inputs_have_a_clock_binding(ctest_t *test) {
    CHECK(test, bound(DEMO_SERVED_FRONT, MCP_CLOCK_TICK));
    CHECK(test, bound(DEMO_SERVED_TALLY, COUNTS_CLOCK_TICK));
    CHECK(test, !bound(DEMO_SERVED_KIOSK, DESK_ASK));
}

static bool declares_tools(const declare_state *state) {
    return state != NULL && state->table.tool_count > 0;
}

static void t_no_tool_system_is_numbered_above_13(ctest_t *test) {
    served_rows rows[DEMO_SERVED_TABLES + 2];
    uint16_t count = served_rows_find(rows, DEMO_SERVED_TABLES + 2);
    CHECK(test, demo_served_application.system_count <= 13);
    for (uint16_t index = 0; index < count; index++) {
        if (!declares_tools(rows[index].state)) continue;
        CHECK(test, rows[index].state->progress.own.system >= 1 && rows[index].state->progress.own.system <= 13);
        CHECK_EQ_U64(test, rows[index].state->progress.own.system, rows[index].system + 1u);
    }
}

static void t_the_template_host_holds_the_application(ctest_t *test) {
    evhost_config config = demo_served_host;
    CHECK(test, config.application == &demo_served_application);
    config.reserve_bytes = 16777216;
    config.refusal_limit = 8;
    CHECK(test, evhost_memory_bytes(&config) > 0);
    CHECK(test, evhost_memory_bytes(&config) <= config.memory.size);
    CHECK(test, config.scratch_bytes >= sizeof(mcpserve_scratch));
    CHECK(test, config.scratch_bytes >= sizeof(reply_scratch));
    CHECK_EQ_U64(test, config.tables.kind_cap, DEMO_SERVED_PLAN_KINDS);
}

static void t_the_template_memory_fits_a_replay(ctest_t *test) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = demo_served_host.application;
    config.tables = demo_served_host.tables;
    config.group_bytes = demo_served_host.group_bytes;
    config.window_bytes = demo_served_host.window_bytes;
    CHECK(test, evreplay_memory_bytes(&config) > 0);
    CHECK(test, evreplay_memory_bytes(&config) <= demo_served_host.memory.size);
}

static void t_both_wakes_are_bound_to_the_clock(ctest_t *test) {
    clockbind_table table = {.application = &demo_served_application, .bindings = demo_served_bindings,
                             .count = DEMO_SERVED_BINDINGS};
    clockbind_gap gap = {0, 0};
    CHECK(test, !clockbind_wake_gap(&table, &gap));
    CHECK(test, bound(DEMO_SERVED_FRONT, MCP_CLOCK_WAKE));
    CHECK(test, bound(DEMO_SERVED_TALLY, COUNTS_CLOCK_WAKE));
}

static void t_both_ticking_systems_send_refusals_to_the_clock(ctest_t *test) {
    clockbind_table table = {.application = &demo_served_application, .bindings = demo_served_bindings,
                             .count = DEMO_SERVED_BINDINGS};
    clockbind_gap gap = {0, 0};
    CHECK(test, !clockbind_refusal_gap(&table, &gap));
    CHECK_EQ_U64(test, DEMO_SERVED_BINDINGS, 13);
}

CTEST_SUITE("served_wiring",
            {"every_outlet_has_a_binding", t_every_outlet_has_a_binding},
            {"every_binding_fits_the_root", t_every_binding_fits_the_root},
            {"a_binding_to_the_wrong_driver_does_not_fit", t_a_binding_to_the_wrong_driver_does_not_fit},
            {"only_the_kiosk_answer_is_dropped", t_only_the_kiosk_answer_is_dropped},
            {"the_https_binding_names_fronts_answer", t_the_https_binding_names_fronts_answer},
            {"both_tick_inputs_have_a_clock_binding", t_both_tick_inputs_have_a_clock_binding},
            {"both_wakes_are_bound_to_the_clock", t_both_wakes_are_bound_to_the_clock},
            {"both_ticking_systems_send_refusals_to_the_clock", t_both_ticking_systems_send_refusals_to_the_clock},
            {"no_tool_system_is_numbered_above_13", t_no_tool_system_is_numbered_above_13},
            {"the_template_host_holds_the_application", t_the_template_host_holds_the_application},
            {"the_template_memory_fits_a_replay", t_the_template_memory_fits_a_replay})
