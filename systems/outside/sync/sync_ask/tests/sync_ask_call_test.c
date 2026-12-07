#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

static ask_bench_book book;

static void t_each_system_is_asked_by_its_own_record(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK_EQ_I64(test, sync_ask_bench_ask(SYNC_TOOL_NOW, "{\"system\":\"pos\"}"), EVTEST_OK);
    CHECK(test, ask_bench_wanted_is(0, SYNC_ADAPTER_ICASH));
    CHECK_EQ_I64(test, sync_ask_bench_ask(SYNC_TOOL_NOW, "{\"system\":\"access\"}"), EVTEST_OK);
    CHECK(test, ask_bench_fetch_is(0));
    CHECK_EQ_I64(test, sync_ask_bench_ask(SYNC_TOOL_NOW, "{\"system\":\"website\"}"), EVTEST_OK);
    CHECK(test, ask_bench_wanted_is(0, SYNC_ADAPTER_D1));
    CHECK_EQ_I64(test, sync_ask_bench_ask(SYNC_TOOL_NOW, "{\"system\":\"viva\"}"), EVTEST_OK);
    CHECK(test, ask_bench_wanted_is(0, SYNC_ADAPTER_VIVA));
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, ask_bench_requested("{\"system\":\"pos\"}", SYNC_SYSTEM_POS));
    CHECK(test, ask_bench_requested("{\"system\":\"access\"}", SYNC_SYSTEM_ACCESS));
    CHECK(test, ask_bench_requested("{\"system\":\"website\"}", SYNC_SYSTEM_D1));
    CHECK(test, ask_bench_requested("{\"system\":\"viva\"}", SYNC_SYSTEM_VIVA));
    CHECK(test, ask_bench_requested("{}", SYNC_SYSTEMS_ALL));
}

static void t_every_tool_of_the_sync_table_is_answered_here(ctest_t *test) {
    CHECK_EQ_U64(test, sync_table.tool_count, SYNC_TOOL_COUNT);
    CHECK_EQ_STR(test, sync_table.tools[SYNC_TOOL_STATUS].name, "get_sync_status");
    CHECK_EQ_STR(test, sync_table.tools[SYNC_TOOL_NOW].name, "sync_now");
    CHECK(test, ask_bench_open());
    CHECK(test, ask_bench_status("{}"));
    CHECK(test, ask_bench_requested("{}", SYNC_SYSTEMS_ALL));
    CHECK(test, sync_ask_bench_broken(SYNC_TOOL_COUNT, "{}"));
}

static void t_the_module_handles_one_kind_and_emits_three(ctest_t *test) {
    const ev_handler *handler = &sync_ask_module.handlers[0];
    CHECK_EQ_STR(test, sync_ask_module.name, "sync.ask");
    CHECK_EQ_U64(test, sync_ask_module.handler_count, 1);
    CHECK_EQ_U64(test, sync_ask_module.state_bytes, 0);
    CHECK_EQ_U64(test, sync_ask_module.scratch_bytes, sizeof(sync_ask_scratch));
    CHECK_EQ_U64(test, handler->kind, SYNC_CALL_ASKED);
    CHECK_EQ_U64(test, handler->emit_count, 3);
    CHECK_EQ_U64(test, handler->emits[0].kind, SYNC_RUN_WANTED);
    CHECK_EQ_U64(test, handler->emits[0].most, 3);
    CHECK_EQ_U64(test, handler->emits[1].kind, SYNC_SIGNIN_FETCH_NOW);
    CHECK_EQ_U64(test, handler->emits[1].most, 1);
    CHECK_EQ_U64(test, handler->emits[2].kind, SYNC_ANSWERED);
    CHECK_EQ_U64(test, handler->emits[2].most, 1);
}

static void t_the_call_prefix_is_copied_whole(ctest_t *test) {
    const char *arguments = "{\"system\":\"viva\"}";
    call_request call = {.ticket = {.conn = UINT64_MAX - 5, .person = UINT32_MAX - 7, .tool = SYNC_TOOL_NOW,
                                    .caller = CALL_CALLER_LOGGED},
                         .starts = UINT64_MAX - 11, .address = {.system = CALL_SYSTEM_MAX, .slot = CALL_SLOT_MAX},
                         .args_bytes = (uint32_t)strlen(arguments)};
    CHECK(test, ask_bench_open());
    CHECK_EQ_I64(test, ask_bench_send(&call, arguments, call.args_bytes, false), EVTEST_OK);
    CHECK(test, ask_bench_requests_of(&call, SYNC_SYSTEM_VIVA));
}

static void t_the_call_prefix_of_a_read_and_a_refusal_is_copied_whole(ctest_t *test) {
    const char *refused = "{\"x\":1}";
    call_request call = {.ticket = {.conn = 77, .person = 0, .tool = SYNC_TOOL_STATUS, .caller = CALL_CALLER_READER},
                         .starts = 3, .address = {.system = 1, .slot = 1}, .args_bytes = 2};
    sync_answered read = {.call = call, .outcome = SYNC_OUTCOME_STATUS};
    sync_answered answered = {.outcome = SYNC_OUTCOME_BAD_ARGUMENTS};
    CHECK(test, ask_bench_open());
    CHECK_EQ_I64(test, ask_bench_send(&call, "{}", call.args_bytes, false), EVTEST_OK);
    CHECK(test, ask_bench_only_answered(&read, ""));
    call.args_bytes = (uint32_t)strlen(refused);
    answered.call = call;
    CHECK_EQ_I64(test, ask_bench_send(&call, refused, call.args_bytes, false), EVTEST_OK);
    CHECK(test, ask_bench_only_answered(&answered, "Bad argument x: get_sync_status takes no arguments."));
}

static void t_a_stored_call_asked_is_answered_like_a_fresh_one(ctest_t *test) {
    const char *arguments = "{\"system\":\"Access\"}";
    call_request call = ask_bench_call(SYNC_TOOL_NOW, (uint32_t)strlen(arguments));
    CHECK(test, ask_bench_open());
    CHECK_EQ_I64(test, ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK(test, ask_bench_requests_of(&call, SYNC_SYSTEM_ACCESS));
}

static bool dropped_by_the_kit(const call_request *call, const char *arguments) {
    if (ask_bench_send(call, arguments, (uint32_t)strlen(arguments), true) != EVTEST_OK) return false;
    return evtest_output_count(ask_bench_get()) == 0u;
}

static void t_an_envelope_out_of_range_is_dropped_without_an_answer(ctest_t *test) {
    const char *arguments = "{}";
    call_request call = ask_bench_call(SYNC_TOOL_NOW, 2);
    CHECK(test, ask_bench_open());
    call.ticket.caller = 0;
    CHECK(test, dropped_by_the_kit(&call, arguments));
    call = ask_bench_call(CALL_TOOL_MAX + 1, 2);
    CHECK(test, dropped_by_the_kit(&call, arguments));
    call = ask_bench_call(SYNC_TOOL_NOW, 2);
    call.address.slot = CALL_SLOT_MAX + 1;
    CHECK(test, dropped_by_the_kit(&call, arguments));
    call = ask_bench_call(SYNC_TOOL_NOW, 2);
    call.address.system = 0;
    CHECK(test, dropped_by_the_kit(&call, arguments));
}

static bool dropped_directly(const call_request *call, const char *arguments) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(sync_ask_scratch)};
    ask_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_reserved_byte_or_a_long_args_count_is_dropped_unanswered(ctest_t *test) {
    const char *arguments = "{}";
    call_request call = ask_bench_call(SYNC_TOOL_NOW, 2);
    call.ticket.reserved = 1;
    CHECK(test, dropped_directly(&call, arguments));
    call = ask_bench_call(SYNC_TOOL_NOW, 2);
    call.address.system = CALL_SYSTEM_MAX + 1;
    CHECK(test, dropped_directly(&call, arguments));
    call = ask_bench_call(SYNC_TOOL_NOW, CALL_ARGS_MAX + 1);
    CHECK(test, dropped_directly(&call, arguments));
    call = ask_bench_call(SYNC_TOOL_NOW, 2);
    call.ticket.caller = CALL_CALLER_LOGGED + 1;
    CHECK(test, dropped_directly(&call, arguments));
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, !dropped_directly(&call, arguments));
    CHECK_EQ_U64(test, book.commits, 5);
}

CTEST_SUITE("sync_ask_call",
    {"each_system_is_asked_by_its_own_record", t_each_system_is_asked_by_its_own_record},
    {"every_request_ends_with_answered", t_every_request_ends_with_answered},
    {"every_tool_of_the_sync_table_is_answered_here", t_every_tool_of_the_sync_table_is_answered_here},
    {"the_module_handles_one_kind_and_emits_three", t_the_module_handles_one_kind_and_emits_three},
    {"the_call_prefix_is_copied_whole", t_the_call_prefix_is_copied_whole},
    {"the_call_prefix_of_a_read_and_a_refusal_is_copied_whole",
     t_the_call_prefix_of_a_read_and_a_refusal_is_copied_whole},
    {"a_stored_call_asked_is_answered_like_a_fresh_one", t_a_stored_call_asked_is_answered_like_a_fresh_one},
    {"an_envelope_out_of_range_is_dropped_without_an_answer",
     t_an_envelope_out_of_range_is_dropped_without_an_answer},
    {"a_reserved_byte_or_a_long_args_count_is_dropped_unanswered",
     t_a_reserved_byte_or_a_long_args_count_is_dropped_unanswered})
