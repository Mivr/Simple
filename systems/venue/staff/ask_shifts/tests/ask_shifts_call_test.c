#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

static bench_book book;

static const char internal_failure[] = "the staff data is not available";

static bool direct_broken(const bench_book *seen, const call_request *call) {
    staff_answered_shifts answered;
    if (seen->commits != 1u || seen->reserved_kind != STAFF_ANSWERED_SHIFTS) return false;
    if (seen->reserved_bytes != STAFF_ANSWERED_SHIFTS_BYTES + strlen(internal_failure)) return false;
    memcpy(&answered, seen->bytes, sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.outcome != STAFF_OUTCOME_REFUSED) return false;
    if (answered.reason != 0u || answered.text_bytes != strlen(internal_failure)) return false;
    return memcmp(seen->bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0;
}

static void t_missing_slices_and_bind_problems_are_reported(ctest_t *test) {
    static const char arguments[] = "{\"date\":\"2026-12-05\"}";
    call_request call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, sizeof arguments - 1u);
    bench_scene_state scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                               .scratch_bytes = sizeof(ask_shifts_scratch)};
    book.without_state = true;
    bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    book.without_state = false;
    scene.scratch_bytes = 0;
    bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    scene.scratch_bytes = sizeof(ask_shifts_scratch) - 1u;
    bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    scene.tail_bytes = sizeof arguments - 2u;
    scene.scratch_bytes = sizeof(ask_shifts_scratch);
    bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_with_state_and_scratch_the_direct_call_reads(ctest_t *test) {
    static const char arguments[] = "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-06\"}";
    call_request call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, sizeof arguments - 1u);
    bench_scene_state scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                               .scratch_bytes = sizeof(ask_shifts_scratch)};
    staff_answered_shifts answered;
    book.without_state = false;
    bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_kind, STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_U64(test, book.reserved_bytes, STAFF_ANSWERED_SHIFTS_BYTES);
    memcpy(&answered, book.bytes, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_READ);
    CHECK_EQ_U64(test, answered.target, STAFF_TARGET_RANGE);
    CHECK_EQ_I64(test, answered.to_night - answered.from_night, 1);
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *test) {
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_LIST_SHIFTS, "[]"));
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_LIST_POSITIONS, "null"));
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_SET_POSITION, "{\"id\":1,\"id\":2}"));
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_ADD_SHIFT, "{"));
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_MY_SHIFTS, ""));
}

static void t_a_tool_past_the_staff_tools_is_broken(ctest_t *test) {
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_COUNT, "{}"));
    CHECK(test, ask_shifts_bench_broken(CALL_TOOL_MAX, "{}"));
}

static void t_the_labour_tools_are_left_to_the_labour_module(ctest_t *test) {
    CHECK(test, ask_shifts_bench_scene());
    for (uint16_t tool = STAFF_TOOL_LIST_CONTRACTS; tool < STAFF_TOOL_COUNT; tool++) {
        CHECK(test, ask_shifts_bench_silent(tool, "{}"));
        CHECK(test, ask_shifts_bench_silent(tool, "[]"));
    }
}

static bool dropped_directly(const call_request *call) {
    bench_scene_state scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2,
                               .scratch_bytes = sizeof(ask_shifts_scratch)};
    book.without_state = false;
    bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, 2);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, 2);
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
    call_request call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, 2);
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = ask_shifts_bench_call(STAFF_TOOL_LIST_SHIFTS, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_unknown_keys_are_echoed_as_shifttool_echoed_them(ctest_t *test) {
    static const char sixty_three[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    char call[128];
    char text[160];
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_refused(STAFF_TOOL_LIST_POSITIONS, "{\"\":1}", "unknown argument ; the tool takes no arguments\n"));
    CHECK(test, bench_refused(STAFF_TOOL_LIST_POSITIONS, "{\"a\\u007fb\":1}",
                              "unknown argument a?b; the tool takes no arguments\n"));
    CHECK(test, ask_shifts_bench_broken(STAFF_TOOL_MY_SHIFTS, "{\"offset\":1,\"x\\u0001\":1,\"offset\":2}"));
    CHECK(test, bench_refused(STAFF_TOOL_MY_SHIFTS, "{\"offset\":-1,\"x\\u0001\":1}",
                              "unknown argument x?; the arguments are offset\n"));
    (void)snprintf(call, sizeof call, "{\"%s\\u00e9\":1}", sixty_three);
    (void)snprintf(text, sizeof text, "unknown argument %s; the tool takes no arguments\n", sixty_three);
    CHECK(test, bench_refused(STAFF_TOOL_LIST_POSITIONS, call, text));
    (void)snprintf(call, sizeof call, "{\"%sbc\":1}", sixty_three);
    (void)snprintf(text, sizeof text, "unknown argument %sb; the tool takes no arguments\n", sixty_three);
    CHECK(test, bench_refused(STAFF_TOOL_LIST_POSITIONS, call, text));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = ask_shifts_bench_call(STAFF_TOOL_LIST_POSITIONS, 2);
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint16_t kind = 0;
    CHECK(test, ask_shifts_bench_scene());
    CHECK_EQ_I64(test, ask_shifts_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, ask_shifts_bench_outputs(), 1);
    CHECK(test, ask_shifts_bench_output(0, &kind, &payload, &bytes));
    CHECK(test, payload != NULL && bytes >= sizeof call && memcmp(payload, &call, sizeof call) == 0);
}

static const char *const one_of_each[ASK_SHIFTS_TOOLS] = {
    "{}",
    "{}",
    "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",\"person\":1}",
    "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",\"slot\":1}",
    "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"dj\"}",
    "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\"}",
    "{}",
    "{\"series_id\":\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\",\"shifts\":[]}",
    "{}",
    "{\"name\":\"runner\"}"};

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const uint16_t kinds[ASK_SHIFTS_TOOLS] = {
        STAFF_ANSWERED_SHIFTS, STAFF_ANSWERED_SHIFTS, STAFF_SHIFTS_ASSIGN,       STAFF_SHIFTS_UNASSIGN,
        STAFF_SHIFTS_ADD,      STAFF_SHIFTS_REMOVE,   STAFF_ANSWERED_SHIFTS,    STAFF_SHIFTS_PUT_DEFAULTS,
        STAFF_ANSWERED_SHIFTS, STAFF_SHIFTS_PUT_POSITION};
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint16_t kind = 0;
    CHECK(test, ask_shifts_bench_scene());
    for (uint16_t tool = 0; tool < ASK_SHIFTS_TOOLS; tool++) {
        CHECK_EQ_I64(test, ask_shifts_bench_ask(tool, one_of_each[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, ask_shifts_bench_outputs(), 1);
        CHECK(test, ask_shifts_bench_output(0, &kind, &payload, &bytes));
        CHECK_EQ_U64(test, kind, kinds[tool]);
    }
}

CTEST_SUITE("ask_shifts_call",
            {"missing_slices_and_bind_problems_are_reported", t_missing_slices_and_bind_problems_are_reported},
            {"with_state_and_scratch_the_direct_call_reads", t_with_state_and_scratch_the_direct_call_reads},
            {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
            {"a_tool_past_the_staff_tools_is_broken", t_a_tool_past_the_staff_tools_is_broken},
            {"the_labour_tools_are_left_to_the_labour_module", t_the_labour_tools_are_left_to_the_labour_module},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"unknown_keys_are_echoed_as_shifttool_echoed_them", t_unknown_keys_are_echoed_as_shifttool_echoed_them},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record})
