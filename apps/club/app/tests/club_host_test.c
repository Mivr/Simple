#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/venue/system/venue_system.h"

enum { MARK_F = 10576176, MARK_S = 14778712, MARK_D = 31457280, MARK_P = 46235992 };

static uint64_t slack(void) {
    return 2u * (uint64_t)club_host.block_bytes;
}

static uint64_t group_with_commit(void) {
    return (uint64_t)club_host.group_bytes + RAWFILE_COMMIT_BYTES + slack();
}

static uint64_t mark_f(void) {
    uint64_t floor = RAWFILE_CUT_HEAD_BYTES + group_with_commit() + RAWFILE_FIRST_GROUP_MAX + slack();
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        floor += (uint64_t)club_application.systems[system]->step_bytes + RAWFILE_COMMIT_BYTES + slack();
    }
    return floor;
}

static uint64_t mark_d(void) {
    uint64_t drain = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        uint64_t inputs = (uint64_t)declared->inbox_inputs + (system == CLUB_FRONT ? 1u : 0u);
        drain += inputs * declared->step_bytes;
    }
    return drain;
}

static void t_every_outlet_has_a_binding(ctest_t *test) {
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        for (uint16_t outlet = 0; outlet < declared->outlet_count; outlet++) {
            CHECK(test, club_bound(system, declared->outlets[outlet].kind));
        }
    }
}

static void t_every_binding_fits_the_root(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        CHECK(test, club_binding_fits(&club_bindings[index]));
    }
}

static void t_a_binding_to_the_wrong_driver_does_not_fit(ctest_t *test) {
    root_binding binding = club_bindings[4];
    binding.driver = ROOT_DRIVER_SOCKET;
    CHECK(test, !club_binding_fits(&binding));
    binding = club_bindings[0];
    binding.driver = ROOT_DRIVER_CONSOLE;
    CHECK(test, !club_binding_fits(&binding));
    binding = club_bindings[7];
    binding.system = CLUB_MONEY;
    CHECK(test, !club_binding_fits(&binding));
}

static void t_fronts_refusal_outlet_is_bound_to_the_socket(ctest_t *test) {
    CHECK(test, club_outlet_of(club_application.systems[CLUB_FRONT], MCP_HTTP_REFUSED));
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].kind != MCP_HTTP_REFUSED) continue;
        CHECK_EQ_U64(test, club_bindings[index].system, CLUB_FRONT);
        CHECK_EQ_U64(test, club_bindings[index].driver, ROOT_DRIVER_SOCKET);
    }
    CHECK(test, club_bound(CLUB_FRONT, MCP_HTTP_REFUSED));
}

static void t_fronts_blob_notice_is_an_input_and_needs_no_binding(ctest_t *test) {
    CHECK(test, club_input_of(club_application.systems[CLUB_FRONT], MCP_IO_BLOB_STORED));
    CHECK(test, !club_bound(CLUB_FRONT, MCP_IO_BLOB_STORED));
    CHECK(test, !club_outlet_of(club_application.systems[CLUB_FRONT], MCP_IO_BLOB_STORED));
}

static void t_the_https_binding_names_fronts_answer(ctest_t *test) {
    const root_binding *binding = &club_bindings[5];
    CHECK_EQ_U64(test, binding->driver, ROOT_DRIVER_HTTPS);
    CHECK_EQ_U64(test, binding->kind, MCP_OUTCALL_REQUEST);
    CHECK_EQ_U64(test, binding->reply, MCP_OUTCALL_ANSWERED);
}

static void t_every_tick_input_has_a_clock_binding(ctest_t *test) {
    uint16_t clocks = 0;
    CHECK(test, club_bound(CLUB_FRONT, MCP_CLOCK_TICK));
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].driver == ROOT_DRIVER_CLOCK) clocks++;
    }
    CHECK_EQ_U64(test, clocks, 6);
    CHECK_EQ_U64(test, club_application.systems[CLUB_VENUE]->input_count, 5);
}

static void t_the_marks_are_computed_from_the_declared_budgets(ctest_t *test) {
    uint64_t group = group_with_commit();
    CHECK_EQ_U64(test, mark_f(), MARK_F);
    CHECK_EQ_U64(test, mark_f() + group, MARK_S);
    CHECK_EQ_U64(test, mark_d(), MARK_D);
    CHECK_EQ_U64(test, evhost_drain_bytes(&club_host), MARK_D);
    CHECK_EQ_U64(test, mark_f() + group + mark_d(), MARK_P);
}

static void t_the_marks_differ_from_the_predictions_as_the_readme_lists(ctest_t *test) {
    CHECK_EQ_U64(test, MARK_F - 9502944u, 1073232);
    CHECK_EQ_U64(test, MARK_S - 13705480u, 1073232);
    CHECK_EQ_U64(test, MARK_D - 20971520u, 10485760);
    CHECK_EQ_U64(test, MARK_P - 34677000u, 11558992);
}

static void t_the_group_is_the_largest_step_budget(ctest_t *test) {
    uint32_t largest = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        if (club_application.systems[system]->step_bytes > largest) largest = club_application.systems[system]->step_bytes;
    }
    CHECK_EQ_U64(test, club_host.group_bytes, largest);
    CHECK_EQ_U64(test, club_host.group_bytes, 4194304);
}

static void t_the_template_host_holds_the_application(ctest_t *test) {
    evhost_config config = club_host;
    CHECK(test, config.application == &club_application);
    CHECK_EQ_U64(test, evhost_memory_bytes(&config), 0);
    config.reserve_bytes = mark_d();
    config.refusal_limit = 8;
    CHECK(test, evhost_memory_bytes(&config) > 0);
    CHECK(test, evhost_memory_bytes(&config) <= config.memory.size);
    config.reserve_bytes = mark_d() - 1u;
    CHECK_EQ_U64(test, evhost_memory_bytes(&config), 0);
}

static void t_the_template_tables_and_scratch_hold_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, club_host.tables.kind_cap, CLUB_PLAN_KINDS);
    CHECK_EQ_U64(test, club_host.tables.ref_cap, CLUB_PLAN_REFS);
    CHECK_EQ_U64(test, club_host.tables.instance_cap, CLUB_PLAN_INSTANCES);
    CHECK(test, club_host.scratch_bytes >= sizeof(mcpserve_scratch));
    CHECK(test, club_host.scratch_bytes >= sizeof(reply_scratch));
    CHECK(test, club_host.scratch_bytes >= VENUE_SCRATCH_BYTES);
}

static void t_the_template_memory_fits_a_replay(ctest_t *test) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = club_host.application;
    config.tables = club_host.tables;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    CHECK(test, evreplay_memory_bytes(&config) > 0);
    CHECK(test, evreplay_memory_bytes(&config) <= club_host.memory.size);
    CHECK_EQ_U64(test, club_host.memory.size, 8757328);
}

static void t_only_fronts_close_may_wait(ctest_t *test) {
    CHECK_EQ_U64(test, club_host.wait_kind_count, 1);
    CHECK_EQ_U64(test, club_host.wait_kinds[0].system, CLUB_FRONT);
    CHECK_EQ_U64(test, club_host.wait_kinds[0].kind, MCP_HTTP_CLOSED);
    CHECK(test, club_input_of(club_application.systems[CLUB_FRONT], MCP_HTTP_CLOSED));
}

CTEST_SUITE("club_host",
            {"every_outlet_has_a_binding", t_every_outlet_has_a_binding},
            {"every_binding_fits_the_root", t_every_binding_fits_the_root},
            {"a_binding_to_the_wrong_driver_does_not_fit", t_a_binding_to_the_wrong_driver_does_not_fit},
            {"fronts_refusal_outlet_is_bound_to_the_socket", t_fronts_refusal_outlet_is_bound_to_the_socket},
            {"fronts_blob_notice_is_an_input_and_needs_no_binding",
             t_fronts_blob_notice_is_an_input_and_needs_no_binding},
            {"the_https_binding_names_fronts_answer", t_the_https_binding_names_fronts_answer},
            {"every_tick_input_has_a_clock_binding", t_every_tick_input_has_a_clock_binding},
            {"the_marks_are_computed_from_the_declared_budgets", t_the_marks_are_computed_from_the_declared_budgets},
            {"the_marks_differ_from_the_predictions_as_the_readme_lists",
             t_the_marks_differ_from_the_predictions_as_the_readme_lists},
            {"the_group_is_the_largest_step_budget", t_the_group_is_the_largest_step_budget},
            {"the_template_host_holds_the_application", t_the_template_host_holds_the_application},
            {"the_template_tables_and_scratch_hold_the_plan", t_the_template_tables_and_scratch_hold_the_plan},
            {"the_template_memory_fits_a_replay", t_the_template_memory_fits_a_replay},
            {"only_fronts_close_may_wait", t_only_fronts_close_may_wait})
