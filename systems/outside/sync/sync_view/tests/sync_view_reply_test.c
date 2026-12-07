#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static bool one_reply_for(uint16_t tool, uint8_t outcome, uint8_t systems) {
    sync_answered answered = view_bench_answered(tool, outcome, systems);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    if (sync_view_bench_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(sync_view_bench_get()) != 1u) return false;
    if (!evtest_output(sync_view_bench_get(), 0, &head, &payload) || head.kind != SYNC_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == sync_view_bench_conn() && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    for (uint16_t tool = 0; tool <= SYNC_TOOL_COUNT; tool++) {
        for (uint8_t outcome = 0; outcome <= SYNC_OUTCOME_BAD_ARGUMENTS + 1u; outcome++) {
            CHECK(test, one_reply_for(tool, outcome, SYNC_SYSTEMS_ALL));
        }
    }
}

static void t_every_systems_mask_gets_one_reply(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    for (uint32_t systems = 0; systems <= UINT8_MAX; systems++) {
        CHECK(test, one_reply_for(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, (uint8_t)systems));
    }
}

static void t_the_status_and_request_answers_are_not_errors(ctest_t *test) {
    sync_answered status = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    sync_answered request = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEM_VIVA);
    core_str_t text;
    bool is_error = true;
    CHECK(test, sync_view_bench_open());
    CHECK_EQ_I64(test, sync_view_bench_deliver(&status, "", false), EVTEST_OK);
    CHECK(test, sync_view_bench_rendered(&text, &is_error) && !is_error);
    CHECK_EQ_I64(test, sync_view_bench_deliver(&request, "", false), EVTEST_OK);
    CHECK(test, sync_view_bench_rendered(&text, &is_error) && !is_error);
}

static void t_the_module_reads_three_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, sync_view_module.read_count, 3u);
    CHECK_EQ_STR(test, sync_view_module.reads[0].selector, "outside.status");
    CHECK_EQ_STR(test, sync_view_module.reads[1].selector, "outside.venue");
    CHECK_EQ_STR(test, sync_view_module.reads[2].selector, "outside.money");
    CHECK_EQ_U64(test, sync_view_module.handler_count, 1u);
    CHECK_EQ_U64(test, sync_view_module.handlers[0].kind, SYNC_ANSWERED);
    CHECK_EQ_U64(test, sync_view_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, sync_view_module.handlers[0].emits[0].kind, SYNC_CALL_REPLY);
    CHECK_EQ_U64(test, sync_view_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, sync_view_module.state_bytes, 0u);
    CHECK_EQ_U64(test, sync_view_module.selector_count, 0u);
}

static void t_the_module_handles_nothing_else(ctest_t *test) {
    CHECK_EQ_STR(test, sync_view_module.name, "sync.view");
    CHECK_EQ_U64(test, sync_view_module.scratch_bytes, 0u);
    CHECK_EQ_U64(test, sync_view_module.handlers[0].least, sizeof(sync_answered));
}

CTEST_SUITE("sync_view_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"every_systems_mask_gets_one_reply", t_every_systems_mask_gets_one_reply},
            {"the_status_and_request_answers_are_not_errors", t_the_status_and_request_answers_are_not_errors},
            {"the_module_reads_three_selectors_and_emits_one_kind", t_the_module_reads_three_selectors_and_emits_one_kind},
            {"the_module_handles_nothing_else", t_the_module_handles_nothing_else})
