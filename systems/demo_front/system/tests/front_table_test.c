#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/declare/declare.h"
#include "systems/demo_front/system/demo_front_table.h"
#include "systems/demo_front/system/front_system.h"
#include "systems/demo_front/system/tests/front_rig.h"

enum { WIRE_ROOM = 32768 };

static const declare_table *initial_table(void) {
    const declare_state *initial = demo_front_system.subsystems[0].instances[5].initial;
    return initial == NULL ? NULL : &initial->table;
}

static void t_front_table_passes_declare_table_check(ctest_t *test) {
    CHECK_EQ_U64(test, declare_table_check(&demo_front_table), DECLARE_FINE);
}

static void t_front_table_bytes_are_5_6s(ctest_t *test) {
    CHECK_EQ_STR(test, demo_front_server.name, "demo");
    CHECK_EQ_STR(test, demo_front_server.version, "0.1.0");
    CHECK_EQ_STR(test, demo_front_server.instructions,
                 "A sample server with 64 counters. Call the counter family with action add or show.");
    CHECK(test, demo_front_server.service_email == NULL);
    CHECK(test, demo_front_server.service_name == NULL);
    CHECK_EQ_U64(test, demo_front_server.has_directory, 1);
    CHECK_EQ_STR(test, demo_front_families[0].name, "counter");
    CHECK_EQ_STR(test, demo_front_families[0].title, "Counters");
    CHECK_EQ_STR(test, demo_front_families[0].summary, "Add to and show the sample's 64 counters.");
    CHECK_EQ_U64(test, demo_front_families[0].order, 0);
    CHECK_EQ_STR(test, demo_front_actions[0].family, "counter");
    CHECK_EQ_STR(test, demo_front_actions[0].name, "add");
    CHECK_EQ_STR(test, demo_front_actions[0].summary, "Add an amount to a counter and answer its new total.");
    CHECK_EQ_STR(test, demo_front_actions[0].tool, "counter_add");
    CHECK_EQ_STR(test, demo_front_actions[1].family, "counter");
    CHECK_EQ_STR(test, demo_front_actions[1].name, "show");
    CHECK_EQ_STR(test, demo_front_actions[1].summary, "Answer a counter's total.");
    CHECK_EQ_STR(test, demo_front_actions[1].tool, "counter_show");
}

static void t_front_table_has_one_endpoint_and_no_tools(ctest_t *test) {
    CHECK_EQ_STR(test, demo_front_endpoints[0].path, "/mcp");
    CHECK_EQ_U64(test, demo_front_endpoints[0].verbs, 1u << (HTTPROUTE_POST - 1));
    CHECK_EQ_U64(test, demo_front_endpoints[0].serve, 1);
    CHECK_EQ_U64(test, demo_front_endpoints[0].order, 0);
    CHECK_EQ_U64(test, demo_front_table.tool_count, 0);
    CHECK_EQ_U64(test, demo_front_table.family_count, 1);
    CHECK_EQ_U64(test, demo_front_table.action_count, 2);
    CHECK_EQ_U64(test, demo_front_table.endpoint_count, 1);
    CHECK(test, demo_front_table.tools == NULL);
}

static void t_every_row_writes_and_reads_back(ctest_t *test) {
    static unsigned char wire[WIRE_ROOM];
    static const declare_ref refs[] = {{DECLARE_SERVER, 0, 0}, {DECLARE_FAMILY, 0, 0}, {DECLARE_ACTION, 0, 0},
                                       {DECLARE_ACTION, 0, 1}, {DECLARE_ENDPOINT, 0, 0}};
    declare_view view;
    for (uint32_t index = 0; index < sizeof refs / sizeof refs[0]; index++) {
        uint32_t bytes = declare_wire_write(&demo_front_table, refs[index], wire, sizeof wire);
        CHECK(test, bytes > 0u);
        CHECK_EQ_U64(test, bytes, declare_wire_bytes(&demo_front_table, refs[index]));
        CHECK(test, declare_wire_read(wire, bytes, refs[index].row_kind, &view));
    }
}

static void t_the_initial_table_equals_demo_front_table(ctest_t *test) {
    const declare_table *initial = initial_table();
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK(test, initial->families == demo_front_table.families);
    CHECK(test, initial->actions == demo_front_table.actions);
    CHECK(test, initial->server == demo_front_table.server);
    CHECK(test, initial->endpoints == demo_front_table.endpoints);
    CHECK(test, initial->tools == demo_front_table.tools);
    CHECK_EQ_U64(test, initial->tool_count, demo_front_table.tool_count);
    CHECK_EQ_U64(test, initial->family_count, demo_front_table.family_count);
    CHECK_EQ_U64(test, initial->action_count, demo_front_table.action_count);
    CHECK_EQ_U64(test, initial->endpoint_count, demo_front_table.endpoint_count);
}

static void t_front_and_standin_tables_pass_together(ctest_t *test) {
    const declare_table *tables[] = {&demo_front_table, &demo_front_rig_standin_table};
    declare_clash clash;
    CHECK_EQ_U64(test, declare_table_check(&demo_front_rig_standin_table), DECLARE_FINE);
    CHECK_EQ_U64(test, declare_tables_check(tables, 2, &clash), DECLARE_FINE);
}

CTEST_SUITE("front_table",
            {"front_table_passes_declare_table_check", t_front_table_passes_declare_table_check},
            {"front_table_bytes_are_5_6s", t_front_table_bytes_are_5_6s},
            {"front_table_has_one_endpoint_and_no_tools", t_front_table_has_one_endpoint_and_no_tools},
            {"every_row_writes_and_reads_back", t_every_row_writes_and_reads_back},
            {"the_initial_table_equals_demo_front_table", t_the_initial_table_equals_demo_front_table},
            {"front_and_standin_tables_pass_together", t_front_and_standin_tables_pass_together})
