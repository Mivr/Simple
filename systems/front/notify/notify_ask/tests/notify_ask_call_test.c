#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"

static const char internal_failure[] = "notifications are not available.";

static bench_sink sink;

static bool run_with(const bench_scene *scene, const call_request *call) {
    ask_bench_run(scene, call, &sink);
    return sink.invalid == 0u;
}

static bool dropped(const call_request *call) {
    bench_scene scene = ask_bench_scene("{}");
    return run_with(&scene, call) && sink.reserves == 0u;
}

static bool broken_with(const bench_scene *scene, const call_request *call) {
    notify_answered answered = {.call = *call, .outcome = NOTIFY_OUTCOME_REFUSED};
    ask_bench_run(scene, call, &sink);
    return notify_ask_bench_answered_is(&sink, &answered, internal_failure);
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = notify_ask_bench_call(NOTIFY_ASK_LIST, 2);
    CHECK(test, notify_ask_bench_open());
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped(&call));
    call = notify_ask_bench_call(NOTIFY_ASK_LIST, 2);
    call.ticket.caller = 0;
    CHECK(test, dropped(&call));
    call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK(test, dropped(&call));
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, !dropped(&call));
    call.ticket.reserved = 1;
    CHECK(test, dropped(&call));
    call = notify_ask_bench_call(NOTIFY_ASK_LIST, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped(&call));
}

static void t_an_envelope_for_another_address_is_dropped(ctest_t *test) {
    call_request call = notify_ask_bench_call(NOTIFY_ASK_LIST, 2);
    CHECK(test, notify_ask_bench_open());
    CHECK(test, !dropped(&call));
    call.address.slot = NOTIFY_SCOPE;
    CHECK(test, dropped(&call));
    call.address = (call_address){.system = BENCH_SYSTEM - 1u, .slot = MCP_SCOPE};
    CHECK(test, dropped(&call));
    call.address = (call_address){.system = 0, .slot = MCP_SCOPE};
    CHECK(test, dropped(&call));
    call.address = (call_address){.system = BENCH_SYSTEM, .slot = 0};
    CHECK(test, dropped(&call));
    call.address = (call_address){.system = CALL_SYSTEM_MAX + 1u, .slot = MCP_SCOPE};
    CHECK(test, dropped(&call));
    call.address = (call_address){.system = BENCH_SYSTEM, .slot = CALL_SLOT_MAX + 1u};
    CHECK(test, dropped(&call));
}

static void t_the_address_is_the_system_of_the_view_and_fronts_table(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_LIST, 2);
    CHECK(test, notify_ask_bench_open());
    scene.system = CALL_SYSTEM_MAX;
    call.address.system = CALL_SYSTEM_MAX;
    CHECK(test, run_with(&scene, &call) && sink.commits == 1u);
    scene.system = 1;
    CHECK(test, run_with(&scene, &call) && sink.reserves == 0u);
    call.address.system = 1;
    CHECK(test, run_with(&scene, &call) && sink.commits == 1u);
    scene.system = 0;
    call.address.system = 0;
    CHECK(test, run_with(&scene, &call) && sink.reserves == 0u);
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_LIST, 2);
    CHECK(test, notify_ask_bench_open());
    scene.scratch_bytes = 0;
    CHECK(test, broken_with(&scene, &call));
    scene.scratch_bytes = sizeof(notify_ask_scratch) - 1u;
    CHECK(test, broken_with(&scene, &call));
    scene.scratch_bytes = sizeof(notify_ask_scratch);
    CHECK(test, !broken_with(&scene, &call));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_MARK, 3);
    CHECK(test, notify_ask_bench_open());
    CHECK(test, broken_with(&scene, &call));
    call.args_bytes = 1;
    CHECK(test, broken_with(&scene, &call));
}

static void t_invalid_json_and_duplicate_keys_are_broken(ctest_t *test) {
    CHECK(test, notify_ask_bench_open());
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, "{"));
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, ""));
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, "{\"offset\":1,\"offset\":2}"));
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_MARK, "{\"\xff\":1}"));
}

static void t_a_tool_past_the_two_is_broken(ctest_t *test) {
    CHECK(test, notify_ask_bench_open());
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_TOOLS, "{}"));
    CHECK(test, notify_ask_bench_broken(CALL_TOOL_MAX, "{}"));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_LIST, 2);
    call.ticket.caller = CALL_CALLER_READER;
    call.ticket.person = 0;
    call.starts = 0;
    CHECK(test, notify_ask_bench_open());
    CHECK(test, run_with(&scene, &call));
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK(test, memcmp(sink.bytes[0], &call, sizeof call) == 0);
}

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    CHECK(test, notify_ask_bench_open() && ask_bench_raise_many(1));
    CHECK(test, notify_ask_bench_ask(NOTIFY_ASK_LIST, "{}")->commits == 1u);
    CHECK_EQ_U64(test, notify_ask_bench_ask(NOTIFY_ASK_LIST, "{}")->kinds[0], NOTIFY_ANSWERED);
    CHECK(test, notify_ask_bench_ask(NOTIFY_ASK_MARK, "{\"notification_id\":1}")->commits == 1u);
    CHECK_EQ_U64(test, notify_ask_bench_ask(NOTIFY_ASK_MARK, "{\"notification_id\":1}")->kinds[0], NOTIFY_MARK_DONE);
    CHECK_EQ_U64(test, notify_ask_bench_ask(NOTIFY_ASK_MARK, "{}")->kinds[0], NOTIFY_ANSWERED);
}

static void t_a_refused_reservation_emits_nothing(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{\"notification_id\":1}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_MARK, scene.tail_bytes);
    CHECK(test, notify_ask_bench_open() && ask_bench_raise_many(1));
    scene.refusing = true;
    ask_bench_run(&scene, &call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 1);
    CHECK_EQ_U64(test, sink.commits, 0);
    scene = ask_bench_scene("{}");
    scene.refusing = true;
    call = notify_ask_bench_call(NOTIFY_ASK_MARK, scene.tail_bytes);
    ask_bench_run(&scene, &call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 1);
    CHECK_EQ_U64(test, sink.commits, 0);
}

CTEST_SUITE("notify_ask_call", {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_envelope_for_another_address_is_dropped", t_an_envelope_for_another_address_is_dropped},
            {"the_address_is_the_system_of_the_view_and_fronts_table",
             t_the_address_is_the_system_of_the_view_and_fronts_table},
            {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"invalid_json_and_duplicate_keys_are_broken", t_invalid_json_and_duplicate_keys_are_broken},
            {"a_tool_past_the_two_is_broken", t_a_tool_past_the_two_is_broken},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record},
            {"a_refused_reservation_emits_nothing", t_a_refused_reservation_emits_nothing})
