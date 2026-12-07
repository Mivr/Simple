#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"

static void t_the_module_wires_into_fronts_notify_beside_mcp(ctest_t *test) {
    const evplan_kind *kind = NULL;
    const evplan_ref *ref = NULL;
    CHECK(test, notify_ask_bench_open());
    kind = evplan_kind_of(ask_bench_plan(), 0, MCP_CALL_REQUEST_4);
    CHECK(test, kind != NULL && kind->handler_count == 1u);
    if (kind == NULL || kind->handler_count != 1u) return;
    ref = evplan_ref_at(ask_bench_plan(), kind->handlers);
    CHECK(test, ref != NULL);
    if (ref == NULL) return;
    CHECK(test, evplan_instance_at(ask_bench_plan(), 0, ref->instance) == ask_bench_instance("notify.ask"));
    CHECK(test, kind->entry == &call_request_4_entry);
}

static void t_the_descriptor_names_what_it_handles_reads_and_emits(ctest_t *test) {
    const ev_handler *handler = &notify_ask_module.handlers[0];
    CHECK_EQ_STR(test, notify_ask_module.name, "notify.ask");
    CHECK_EQ_U64(test, notify_ask_module.handler_count, 1);
    CHECK_EQ_U64(test, handler->kind, MCP_CALL_REQUEST_4);
    CHECK(test, handler->entry == &call_request_4_entry && handler->least == sizeof(call_request));
    CHECK_EQ_U64(test, handler->emit_count, 2);
    CHECK(test, handler->emits[0].kind == NOTIFY_MARK_DONE && handler->emits[0].most == 1u);
    CHECK(test, handler->emits[1].kind == NOTIFY_ANSWERED && handler->emits[1].most == 1u);
    CHECK_EQ_U64(test, notify_ask_module.read_count, 1);
    CHECK_EQ_STR(test, notify_ask_module.reads[0].selector, "notify.list");
    CHECK_EQ_U64(test, notify_ask_module.reads[0].bytes, sizeof(alerts_list));
    CHECK_EQ_U64(test, notify_ask_module.selector_count + notify_ask_module.slot_count, 0);
    CHECK_EQ_U64(test, notify_ask_module.state_bytes, 0);
    CHECK_EQ_U64(test, notify_ask_module.scratch_bytes, 266240);
}

static void t_the_read_resolves_to_the_alerts_list(ctest_t *test) {
    const evplan_instance *instance = NULL;
    CHECK(test, notify_ask_bench_open());
    instance = ask_bench_instance("notify.ask");
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.read_count, 1);
    CHECK(test, instance->view.reads[0].state == (const void *)ask_bench_list());
    CHECK_EQ_U64(test, instance->view.base, NOTIFY_SCOPE * EV_SCOPE_KINDS);
}

static void t_the_table_slot_is_the_mcp_subsystem(ctest_t *test) {
    CHECK_EQ_U64(test, NOTIFY_ASK_TABLE_SLOT, MCP_SCOPE);
    CHECK_EQ_U64(test, NOTIFY_ASK_TABLE_SLOT, 1);
    CHECK_EQ_U64(test, MCP_CALL_REQUEST_4, MCP_SCOPE * EV_SCOPE_KINDS + 12);
    CHECK(test, NOTIFY_ASK_TABLE_SLOT != NOTIFY_SCOPE);
}

static void t_the_tool_indexes_follow_the_golden_order(ctest_t *test) {
    CHECK_EQ_U64(test, NOTIFY_ASK_LIST, 0);
    CHECK_EQ_U64(test, NOTIFY_ASK_MARK, 1);
    CHECK_EQ_U64(test, NOTIFY_ASK_TOOLS, 2);
}

static bench_sink first;
static bench_sink second;

static void t_the_ask_reads_no_time(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{\"notification_id\":1,\"note\":\"x\"}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_MARK, scene.tail_bytes);
    CHECK(test, notify_ask_bench_open() && ask_bench_raise_many(1));
    ask_bench_run(&scene, &call, &first);
    scene.time_us = INT64_MIN;
    ask_bench_run(&scene, &call, &second);
    CHECK(test, second.commits == 1u && memcmp(first.bytes[0], second.bytes[0], first.lengths[0]) == 0);
    scene.time_us = 0;
    ask_bench_run(&scene, &call, &second);
    CHECK(test, first.commits == 1u && memcmp(first.bytes[0], second.bytes[0], first.lengths[0]) == 0);
}

CTEST_SUITE("notify_ask_module",
            {"the_module_wires_into_fronts_notify_beside_mcp", t_the_module_wires_into_fronts_notify_beside_mcp},
            {"the_descriptor_names_what_it_handles_reads_and_emits",
             t_the_descriptor_names_what_it_handles_reads_and_emits},
            {"the_read_resolves_to_the_alerts_list", t_the_read_resolves_to_the_alerts_list},
            {"the_table_slot_is_the_mcp_subsystem", t_the_table_slot_is_the_mcp_subsystem},
            {"the_tool_indexes_follow_the_golden_order", t_the_tool_indexes_follow_the_golden_order},
            {"the_ask_reads_no_time", t_the_ask_reads_no_time})
