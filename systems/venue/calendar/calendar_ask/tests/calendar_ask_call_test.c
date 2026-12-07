#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

static ask_bench_book book;

static const char internal_failure[] = "the calendar is not available";

static bool direct_broken(const ask_bench_book *seen, const call_request *call) {
    calendar_answered answered;
    if (seen->commits != 1u || seen->reserved_kind != CALENDAR_ANSWERED) return false;
    if (seen->reserved_bytes != CALENDAR_ANSWERED_BYTES + strlen(internal_failure)) return false;
    memcpy(&answered, seen->bytes, sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.outcome != CALENDAR_OUTCOME_BROKEN) return false;
    if (answered.text_bytes != strlen(internal_failure)) return false;
    return memcmp(seen->bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0;
}

static bool broken_directly(uint16_t tool, const char *arguments, bool without_state, uint32_t scratch_bytes) {
    call_request call = calendar_ask_bench_call(tool, (uint32_t)strlen(arguments));
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes};
    book.without_state = without_state;
    calendar_ask_bench_direct(&scene, &call, &book);
    book.without_state = false;
    return direct_broken(&book, &call);
}

static void t_a_context_without_calendar_or_call_is_unavailable_for_every_tool(ctest_t *test) {
    for (uint16_t tool = 0; tool < CALENDAR_TOOLS; tool++) {
        CHECK(test, broken_directly(tool, "{\"x\":1}", true, sizeof(calendar_ask_scratch)));
        CHECK(test, broken_directly(tool, "{\"date\":\"2026-12-04\"}", true, sizeof(calendar_ask_scratch)));
    }
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    CHECK(test, broken_directly(CALENDAR_ASK_FIND, "{\"date\":\"2026-12-04\"}", false, 0));
    CHECK(test, broken_directly(CALENDAR_ASK_FIND, "{\"date\":\"2026-12-04\"}", false, sizeof(calendar_ask_scratch) - 1u));
    CHECK(test, !broken_directly(CALENDAR_ASK_FIND, "{\"date\":\"2026-12-04\"}", false, sizeof(calendar_ask_scratch)));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    static const char arguments[] = "{}";
    call_request call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, sizeof arguments);
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                             .scratch_bytes = sizeof(calendar_ask_scratch)};
    calendar_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_invalid_json_and_duplicate_keys_are_broken(ctest_t *test) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, ask_bench_broken(CALENDAR_ASK_FIND, "{"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_FIND, ""));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_UPCOMING, "{\"limit\":1,\"limit\":2}"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_SERIES, "{\"\xff\":1}"));
}

static void t_a_tool_past_the_three_is_broken(ctest_t *test) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, ask_bench_broken(CALENDAR_TOOLS, "{}"));
    CHECK(test, ask_bench_broken(CALL_TOOL_MAX, "{}"));
}

static bool dropped_directly(const call_request *call) {
    ask_bench_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2,
                             .scratch_bytes = sizeof(calendar_ask_scratch)};
    book.without_state = false;
    calendar_ask_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, 2);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, 2);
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
    call_request call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, 2);
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = calendar_ask_bench_call(CALENDAR_ASK_SERIES, 2);
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call.ticket.caller = CALL_CALLER_READER;
    call.address.system = CALL_SYSTEM_MAX;
    CHECK(test, calendar_ask_bench_standard());
    CHECK_EQ_I64(test, calendar_ask_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, calendar_ask_bench_outputs(), 1);
    CHECK(test, calendar_ask_bench_output_payload(0, &payload, &bytes));
    CHECK(test, payload != NULL && bytes == CALENDAR_ANSWERED_BYTES && memcmp(payload, &call, sizeof call) == 0);
}

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const char *const arguments[CALENDAR_TOOLS] = {"{}", "{\"date\":\"2026-12-04\"}", "{}"};
    CHECK(test, calendar_ask_bench_standard());
    for (uint16_t tool = 0; tool < CALENDAR_TOOLS; tool++) {
        CHECK_EQ_I64(test, calendar_ask_bench_ask(tool, arguments[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, calendar_ask_bench_outputs(), 1);
        CHECK_EQ_U64(test, calendar_ask_bench_output_kind(0), CALENDAR_ANSWERED);
    }
}

static void t_the_toolset_upcoming_events_gives_the_wave1_text(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING, .limit = 20};
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{}", &answered));
    answered.limit = 1;
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"limit\":1}", &answered));
    answered.limit = 20;
    answered.brand = 1;
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"party hall\"}", &answered));
    answered.brand = 2;
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"Garden Stage\"}", &answered));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_UPCOMING, "{\"brand\":\"Nobody\"}", "unknown brand"));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_UPCOMING, "{\"limit\":0}", "limit must be an integer from 1 to 50"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_UPCOMING, "[1]"));
}

CTEST_SUITE("calendar_ask_call",
            {"a_context_without_calendar_or_call_is_unavailable_for_every_tool",
             t_a_context_without_calendar_or_call_is_unavailable_for_every_tool},
            {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"invalid_json_and_duplicate_keys_are_broken", t_invalid_json_and_duplicate_keys_are_broken},
            {"a_tool_past_the_three_is_broken", t_a_tool_past_the_three_is_broken},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record},
            {"the_toolset_upcoming_events_gives_the_wave1_text", t_the_toolset_upcoming_events_gives_the_wave1_text})
