#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { GET = MONEY_TOOL_GET_NIGHT_INCOME, LIST = MONEY_TOOL_LIST_INCOME, SET = MONEY_TOOL_SET_NIGHT_FORECAST };

static bench_book book;

static const char internal_failure[] = "the money data is not available.";

static bool direct_broken(const bench_book *seen, const call_request *call) {
    money_answered_money answered;
    if (seen->commits != 1u || seen->reserved_kind != MONEY_ANSWERED_MONEY) return false;
    if (seen->reserved_bytes != MONEY_ANSWERED_MONEY_BYTES + strlen(internal_failure)) return false;
    memcpy(&answered, seen->bytes, sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.outcome != MONEY_OUTCOME_BROKEN) return false;
    if (answered.text_bytes != strlen(internal_failure)) return false;
    return memcmp(seen->bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0;
}

static bool broken_directly(uint16_t tool, const char *arguments, bool without_state, uint32_t scratch_bytes) {
    call_request call = ask_money_bench_call(tool, (uint32_t)strlen(arguments));
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                         .scratch_bytes = scratch_bytes};
    book.without_state = without_state;
    ask_money_bench_direct(&scene, &call, &book);
    book.without_state = false;
    return direct_broken(&book, &call);
}

static void t_a_context_without_the_venue_copy_is_unavailable_for_every_tool(ctest_t *test) {
    for (uint16_t tool = 0; tool < MONEY_TOOLS_OF_MONEY; tool++) {
        CHECK(test, broken_directly(tool, "{\"x\":1}", true, sizeof(ask_money_scratch)));
        CHECK(test, broken_directly(tool, "{\"date\":\"2026-12-04\"}", true, sizeof(ask_money_scratch)));
    }
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    CHECK(test, broken_directly(GET, "{\"date\":\"2026-12-04\"}", false, 0));
    CHECK(test, broken_directly(GET, "{\"date\":\"2026-12-04\"}", false, sizeof(ask_money_scratch) - 1u));
    CHECK(test, !broken_directly(GET, "{\"date\":\"2026-12-04\"}", false, sizeof(ask_money_scratch)));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    static const char arguments[] = "{}";
    call_request call = ask_money_bench_call(LIST, sizeof arguments);
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                         .scratch_bytes = sizeof(ask_money_scratch)};
    ask_money_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_a_tail_longer_than_its_length_is_broken(ctest_t *test) {
    static const char arguments[] = "{\"date\":\"2026-12-04\"}";
    call_request call = ask_money_bench_call(GET, sizeof arguments - 2u);
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                         .scratch_bytes = sizeof(ask_money_scratch)};
    ask_money_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    call.args_bytes = 0;
    ask_money_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_invalid_json_and_duplicate_keys_are_broken(ctest_t *test) {
    CHECK(test, bench_example());
    CHECK(test, bench_broken(GET, "{"));
    CHECK(test, bench_broken(GET, ""));
    CHECK(test, bench_broken(LIST, "{\"offset\":1,\"offset\":2}"));
    CHECK(test, bench_broken(SET, "{\"\xff\":1}"));
    CHECK(test, bench_broken(SET, "{\"date\":\"2026-12-12\",\"expected\":1,\"date\":\"2026-12-13\"}"));
}

static void t_a_tool_past_the_cash_tools_is_broken(ctest_t *test) {
    CHECK(test, bench_example());
    CHECK(test, bench_broken(MONEY_TOOLS, "{}"));
    CHECK(test, bench_broken(CALL_TOOL_MAX, "{\"date\":\"2026-12-04\"}"));
}

static void t_the_cash_tools_are_left_to_their_own_ask(ctest_t *test) {
    CHECK(test, bench_example());
    for (uint16_t tool = MONEY_TOOLS_OF_MONEY; tool < MONEY_TOOLS; tool++) {
        CHECK_EQ_I64(test, ask_money_bench_ask(tool, "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, ask_money_bench_outputs(), 0);
        CHECK_EQ_I64(test, ask_money_bench_ask(tool, "["), EVTEST_OK);
        CHECK_EQ_U64(test, ask_money_bench_outputs(), 0);
    }
}

static bool dropped_directly(const call_request *call) {
    bench_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2,
                         .scratch_bytes = sizeof(ask_money_scratch)};
    book.without_state = false;
    ask_money_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = ask_money_bench_call(LIST, 2);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = ask_money_bench_call(LIST, 2);
    call.ticket.caller = 0;
    CHECK(test, dropped_directly(&call));
    call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK(test, dropped_directly(&call));
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, !dropped_directly(&call));
    call.ticket.reserved = 1;
    CHECK(test, dropped_directly(&call));
}

static void t_an_address_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = ask_money_bench_call(LIST, 2);
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = ask_money_bench_call(LIST, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = ask_money_bench_call(LIST, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
    call.args_bytes = CALL_ARGS_MAX;
    CHECK(test, !dropped_directly(&call));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = ask_money_bench_call(GET, 2);
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call.ticket.caller = CALL_CALLER_READER;
    call.address.system = CALL_SYSTEM_MAX;
    call.address.slot = CALL_SLOT_MAX;
    CHECK(test, bench_example());
    CHECK_EQ_I64(test, ask_money_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, ask_money_bench_outputs(), 1);
    CHECK(test, bench_output_payload(0, &payload, &bytes));
    CHECK(test, payload != NULL && bytes == MONEY_ANSWERED_MONEY_BYTES + 29u);
    CHECK(test, memcmp(payload, &call, sizeof call) == 0);
    CHECK(test, memcmp(payload + MONEY_ANSWERED_MONEY_BYTES, "give either date or event_id.", 29) == 0);
}

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const char *const arguments[MONEY_TOOLS_OF_MONEY] = {
        "{\"date\":\"2026-12-04\"}", "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-04\"}",
        "{\"date\":\"2026-12-04\",\"expected\":1}"};
    static const uint16_t kinds[MONEY_TOOLS_OF_MONEY] = {MONEY_ANSWERED_MONEY, MONEY_ANSWERED_MONEY,
                                                         MONEY_FORECAST_PUT};
    CHECK(test, bench_example());
    for (uint16_t tool = 0; tool < MONEY_TOOLS_OF_MONEY; tool++) {
        CHECK_EQ_I64(test, ask_money_bench_ask(tool, arguments[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, ask_money_bench_outputs(), 1);
        CHECK_EQ_U64(test, ask_money_bench_output_kind(0), kinds[tool]);
        CHECK_EQ_I64(test, ask_money_bench_ask(tool, "{\"x\":1}"), EVTEST_OK);
        CHECK_EQ_U64(test, ask_money_bench_outputs(), 1);
        CHECK_EQ_U64(test, ask_money_bench_output_kind(0), MONEY_ANSWERED_MONEY);
    }
}

static void t_the_module_reads_the_venue_copy_and_keeps_no_state(ctest_t *test) {
    const ev_handler *handler = &ask_money_module.handlers[0];
    CHECK(test, strcmp(ask_money_module.name, "money.ask_money") == 0);
    CHECK_EQ_U64(test, ask_money_module.handler_count, 1);
    CHECK_EQ_U64(test, handler->kind, MONEY_CALL_ASKED);
    CHECK_EQ_U64(test, handler->emit_count, 2);
    CHECK_EQ_U64(test, handler->emits[0].most + handler->emits[1].most, 2);
    CHECK_EQ_U64(test, ask_money_module.read_count, 1);
    CHECK(test, strcmp(ask_money_module.reads[0].selector, "money.venue") == 0);
    CHECK_EQ_U64(test, ask_money_module.reads[0].bytes, sizeof(money_venue_venue));
    CHECK_EQ_U64(test, ask_money_module.state_bytes, 0);
    CHECK_EQ_U64(test, ask_money_module.scratch_bytes, sizeof(ask_money_scratch));
}

CTEST_SUITE("ask_money_call",
            {"a_context_without_the_venue_copy_is_unavailable_for_every_tool",
             t_a_context_without_the_venue_copy_is_unavailable_for_every_tool},
            {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"a_tail_longer_than_its_length_is_broken", t_a_tail_longer_than_its_length_is_broken},
            {"invalid_json_and_duplicate_keys_are_broken", t_invalid_json_and_duplicate_keys_are_broken},
            {"a_tool_past_the_cash_tools_is_broken", t_a_tool_past_the_cash_tools_is_broken},
            {"the_cash_tools_are_left_to_their_own_ask", t_the_cash_tools_are_left_to_their_own_ask},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record},
            {"the_module_reads_the_venue_copy_and_keeps_no_state",
             t_the_module_reads_the_venue_copy_and_keeps_no_state})
