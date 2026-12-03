#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/system/front_system.h"

static const char *const instance_names[FRONT_INSTANCES] = {
    "http.route",       "mcpserve.serve", "mcpserve.reply", "caller.directory", "endpoints.table",
    "declare.rows",     "signin.check",   "signin.fetch",   "outcall.queue"};

static const ev_subsystem *front_mcp(void) {
    return &front_system.subsystems[0];
}

static void t_the_system_is_front_with_mcp_and_notify(ctest_t *test) {
    CHECK_EQ_STR(test, front_system.name, "front");
    CHECK_EQ_U64(test, front_system.subsystem_count, 2);
    CHECK_EQ_STR(test, front_mcp()->name, "mcp");
    CHECK(test, front_mcp()->catalog == &mcp_catalog);
    CHECK_EQ_STR(test, front_system.subsystems[1].name, "notify");
    CHECK(test, front_system.subsystems[1].catalog == &notify_catalog);
    CHECK_EQ_U64(test, front_system.subsystems[1].instance_count, 0);
    CHECK_EQ_U64(test, front_system.shared_count, 0);
    CHECK(test, front_system.foreign == NULL);
}

static void t_the_nine_instances_are_in_the_order_of_d9(ctest_t *test) {
    CHECK_EQ_U64(test, front_mcp()->instance_count, FRONT_INSTANCES);
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        CHECK_EQ_STR(test, front_mcp()->instances[index].module->name, instance_names[index]);
    }
}

static void t_each_state_object_is_as_big_as_its_module_says(ctest_t *test) {
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        const ev_instance *instance = &front_mcp()->instances[index];
        CHECK_EQ_U64(test, instance->state_bytes, instance->module->state_bytes);
        CHECK_EQ_U64(test, instance->state != NULL, instance->state_bytes > 0u);
    }
}

static void t_only_the_serve_slot_of_system_1_is_bound(ctest_t *test) {
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        const ev_instance *instance = &front_mcp()->instances[index];
        CHECK_EQ_U64(test, instance->bind_count, index == 1u ? 1u : 0u);
    }
    CHECK_EQ_U64(test, front_mcp()->instances[1].binds[0].slot, MCPSERVE_ENVELOPE_SLOT_FIRST);
    CHECK_EQ_U64(test, front_mcp()->instances[1].binds[0].kind, MCP_CALL_REQUEST_1);
}

static void t_inputs_are_the_seven_that_have_a_subscriber(ctest_t *test) {
    static const uint16_t kinds[] = {MCP_HTTP_RECEIVED, MCP_HTTP_REFUSED, MCP_HTTP_CLOSED, MCP_CLOCK_TICK,
                                     MCP_OUTCALL_ANSWERED, MCP_SIGNIN_ISSUER, MCP_IO_BLOB_STORED};
    CHECK_EQ_U64(test, front_system.input_count, 7);
    for (uint16_t index = 0; index < 7; index++) CHECK_EQ_U64(test, front_system.inputs[index].kind, kinds[index]);
}

static void t_front_declares_io_blob_stored(ctest_t *test) {
    const ev_instance *queue = &front_mcp()->instances[FRONT_INSTANCES - 1u];
    const outcall_state *initial = queue->initial;
    CHECK(test, front_system.inputs[6].entry == &io_blob_stored_entry);
    CHECK_EQ_U64(test, front_system.inputs[6].kind, MCP_IO_BLOB_STORED);
    CHECK_EQ_STR(test, queue->module->name, "outcall.queue");
    CHECK(test, initial != NULL);
    CHECK_EQ_U64(test, initial->blobs.system, FRONT_SYSTEM_NUMBER);
}

static void t_outlets_are_the_five_after_ax3(ctest_t *test) {
    static const uint16_t kinds[] = {MCP_HTTP_SEND, MCP_HTTP_RECEIVED, MCP_IO_LINE, MCP_OUTCALL_REQUEST};
    CHECK_EQ_U64(test, front_system.outlet_count, 5);
    for (uint16_t index = 0; index < 4; index++) CHECK_EQ_U64(test, front_system.outlets[index].kind, kinds[index]);
}

static void t_outlets_include_http_refused(ctest_t *test) {
    CHECK_EQ_U64(test, front_system.outlets[4].kind, MCP_HTTP_REFUSED);
    CHECK(test, front_system.outlets[4].entry == &http_refused_entry);
}

static void t_budgets_are_those_of_7_3(ctest_t *test) {
    CHECK_EQ_U64(test, front_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, front_system.inbox_bytes, 131072);
    CHECK_EQ_U64(test, front_system.step_bytes, 2097152);
}

CTEST_SUITE("front_instances",
            {"the_system_is_front_with_mcp_and_notify", t_the_system_is_front_with_mcp_and_notify},
            {"the_nine_instances_are_in_the_order_of_d9", t_the_nine_instances_are_in_the_order_of_d9},
            {"each_state_object_is_as_big_as_its_module_says", t_each_state_object_is_as_big_as_its_module_says},
            {"only_the_serve_slot_of_system_1_is_bound", t_only_the_serve_slot_of_system_1_is_bound},
            {"inputs_are_the_seven_that_have_a_subscriber", t_inputs_are_the_seven_that_have_a_subscriber},
            {"front_declares_io_blob_stored", t_front_declares_io_blob_stored},
            {"outlets_are_the_five_after_ax3", t_outlets_are_the_five_after_ax3},
            {"outlets_include_http_refused", t_outlets_include_http_refused},
            {"budgets_are_those_of_7_3", t_budgets_are_those_of_7_3})
