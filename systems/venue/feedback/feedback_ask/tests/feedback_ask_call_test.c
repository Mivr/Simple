#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static ask_bench_book book;

static const char internal_failure[] = "the requests are not available";

static const char *const good_arguments[FEEDBACK_TOOLS] = {
    "{\"title\":\"a\"}", "{\"title\":\"b\"}", "{}", "{\"id\":1}", "{\"id\":1,\"text\":\"c\"}", "{\"id\":1,\"title\":\"d\"}",
    "{\"id\":1}", "{\"id\":1,\"status\":\"planned\"}"};

static const uint16_t sent_kinds[FEEDBACK_TOOLS] = {FEEDBACK_OPEN,    FEEDBACK_OPEN,    FEEDBACK_ANSWERED,
                                                    FEEDBACK_ANSWERED, FEEDBACK_COMMENT, FEEDBACK_EDIT,
                                                    FEEDBACK_SET_STATUS, FEEDBACK_SET_STATUS};

static bool direct_broken(const ask_bench_book *seen, const call_request *call) {
    feedback_answered answered;
    if (seen->commits != 1u || seen->reserved_kind != FEEDBACK_ANSWERED) return false;
    if (seen->reserved_bytes != FEEDBACK_ANSWERED_BYTES + strlen(internal_failure)) return false;
    memcpy(&answered, seen->bytes, sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.outcome != FEEDBACK_OUTCOME_REFUSED) return false;
    if (answered.reason != 0u || answered.text_bytes != strlen(internal_failure)) return false;
    return memcmp(seen->bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0;
}

static bool broken_directly(uint16_t tool, const char *arguments, bool without_state, uint32_t scratch_bytes) {
    call_request call = feedback_ask_bench_call(tool, (uint32_t)strlen(arguments));
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes, .book = ask_bench_book_state()};
    book.without_state = without_state;
    feedback_ask_bench_direct(&scene, &call, &book);
    book.without_state = false;
    return direct_broken(&book, &call);
}

static void t_a_context_without_the_book_is_unavailable_for_every_tool(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    for (uint16_t tool = 0; tool < FEEDBACK_TOOLS; tool++) {
        CHECK(test, broken_directly(tool, good_arguments[tool], true, sizeof(feedback_ask_scratch)));
        CHECK(test, !broken_directly(tool, good_arguments[tool], false, sizeof(feedback_ask_scratch)));
    }
}

static void t_no_scratch_or_a_small_one_is_broken(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, broken_directly(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1}", false, 0));
    CHECK(test, broken_directly(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1}", false, sizeof(feedback_ask_scratch) - 1u));
    CHECK(test, !broken_directly(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1}", false, sizeof(feedback_ask_scratch)));
}

static void t_a_tail_unlike_its_length_is_broken(ctest_t *test) {
    static const char arguments[] = "{}";
    call_request call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, sizeof arguments);
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                             .scratch_bytes = sizeof(feedback_ask_scratch), .book = ask_bench_book_state()};
    CHECK(test, ask_bench_reset());
    feedback_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_invalid_json_and_duplicate_keys_are_broken(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, feedback_ask_bench_broken(FEEDBACK_TOOL_GET_REQUEST, "{"));
    CHECK(test, feedback_ask_bench_broken(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1,\"id\":1}"));
    CHECK(test, feedback_ask_bench_broken(FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"\xff\"}"));
    CHECK(test, feedback_ask_bench_broken(FEEDBACK_TOOL_LIST_REQUESTS, "7"));
}

static void t_a_tool_past_the_eight_is_broken(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, feedback_ask_bench_broken(FEEDBACK_TOOLS, "{}"));
    CHECK(test, feedback_ask_bench_broken(CALL_TOOL_MAX, "{}"));
}

static bool dropped_directly(const call_request *call) {
    ask_bench_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2,
                             .scratch_bytes = sizeof(feedback_ask_scratch), .book = ask_bench_book_state()};
    book.without_state = false;
    feedback_ask_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, 2);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, 2);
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
    call_request call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, 2);
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = feedback_ask_bench_call(FEEDBACK_TOOL_LIST_REQUESTS, 2);
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call.ticket.caller = CALL_CALLER_READER;
    call.address.system = CALL_SYSTEM_MAX;
    CHECK(test, ask_bench_reset());
    CHECK_EQ_I64(test, feedback_ask_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, feedback_ask_bench_outputs(), 1);
    CHECK(test, feedback_ask_bench_output_payload(0, &payload, &bytes));
    CHECK(test, payload != NULL && bytes == FEEDBACK_ANSWERED_BYTES && memcmp(payload, &call, sizeof call) == 0);
}

static void t_every_tool_sends_one_record_with_the_call_prefix(ctest_t *test) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    CHECK(test, ask_bench_one_request());
    for (uint16_t tool = 0; tool < FEEDBACK_TOOLS; tool++) {
        call_request call = feedback_ask_bench_call(tool, (uint32_t)strlen(good_arguments[tool]));
        CHECK_EQ_I64(test, feedback_ask_bench_ask(tool, good_arguments[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, feedback_ask_bench_outputs(), 1);
        CHECK_EQ_U64(test, feedback_ask_bench_output_kind(0), sent_kinds[tool]);
        CHECK(test, feedback_ask_bench_output_payload(0, &payload, &bytes));
        CHECK(test, payload != NULL && bytes >= sizeof call && memcmp(payload, &call, sizeof call) == 0);
    }
}

static void t_every_tool_answers_a_bad_argument_with_one_record(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    for (uint16_t tool = 0; tool < FEEDBACK_TOOLS; tool++) {
        CHECK_EQ_I64(test, feedback_ask_bench_ask(tool, "{\"zz\":1}"), EVTEST_OK);
        CHECK_EQ_U64(test, feedback_ask_bench_outputs(), 1);
        CHECK_EQ_U64(test, feedback_ask_bench_output_kind(0), FEEDBACK_ANSWERED);
    }
}

CTEST_SUITE("feedback_ask_call",
            {"a_context_without_the_book_is_unavailable_for_every_tool",
             t_a_context_without_the_book_is_unavailable_for_every_tool},
            {"no_scratch_or_a_small_one_is_broken", t_no_scratch_or_a_small_one_is_broken},
            {"a_tail_unlike_its_length_is_broken", t_a_tail_unlike_its_length_is_broken},
            {"invalid_json_and_duplicate_keys_are_broken", t_invalid_json_and_duplicate_keys_are_broken},
            {"a_tool_past_the_eight_is_broken", t_a_tool_past_the_eight_is_broken},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_sends_one_record_with_the_call_prefix", t_every_tool_sends_one_record_with_the_call_prefix},
            {"every_tool_answers_a_bad_argument_with_one_record", t_every_tool_answers_a_bad_argument_with_one_record})
