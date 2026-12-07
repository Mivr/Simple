#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

static bench_book book;

static const char internal_failure[] = "the labour tools are not available.";
static const char no_arguments[] = "{}";

static bool direct_broken(const bench_book *seen, const call_request *call) {
    staff_answered_records answered;
    if (seen->commits != 1u || seen->reserved_kind != STAFF_ANSWERED_RECORDS) return false;
    if (seen->reserved_bytes != sizeof answered + strlen(internal_failure)) return false;
    memcpy(&answered, seen->bytes, sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.outcome != STAFF_OUTCOME_REFUSED) return false;
    if (answered.reason != 0u || answered.text_bytes != strlen(internal_failure)) return false;
    return memcmp(seen->bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0;
}

static bench_scene_state scene_of(const char *arguments) {
    bench_scene_state scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                               .scratch_bytes = sizeof(ask_labour_scratch)};
    return scene;
}

static void t_missing_state_scratch_or_tail_answers_the_failure(ctest_t *test) {
    call_request call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
    bench_scene_state scene = scene_of(no_arguments);
    book.without_state = true;
    labour_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    book.without_state = false;
    scene.scratch_bytes = 0;
    labour_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    scene.scratch_bytes = sizeof(ask_labour_scratch) - 1u;
    labour_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    scene = scene_of(no_arguments);
    scene.tail_bytes = 1;
    labour_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    call.args_bytes = 1;
    scene = scene_of(no_arguments);
    labour_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_with_state_and_scratch_the_direct_call_reads(ctest_t *test) {
    call_request call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
    bench_scene_state scene = scene_of(no_arguments);
    staff_answered_records answered;
    book.without_state = false;
    labour_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_kind, STAFF_ANSWERED_RECORDS);
    CHECK_EQ_U64(test, book.reserved_bytes, sizeof answered);
    memcpy(&answered, book.bytes, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_READ);
}

static bool direct_month_required(const bench_scene_state *scene, const call_request *call) {
    static const char required[] = "month: required.";
    staff_answered_report answered;
    book.without_state = false;
    labour_bench_direct(scene, call, &book);
    if (book.commits != 1u || book.reserved_kind != STAFF_ANSWERED_REPORT) return false;
    if (book.reserved_bytes != sizeof answered + strlen(required)) return false;
    memcpy(&answered, book.bytes, sizeof answered);
    if (answered.outcome != STAFF_OUTCOME_BAD_ARGUMENTS || answered.text_bytes != strlen(required)) return false;
    return memcmp(book.bytes + sizeof answered, required, strlen(required)) == 0;
}

static void t_a_step_time_outside_the_calendar_needs_a_month(ctest_t *test) {
    call_request call = labour_bench_call(STAFF_TOOL_GET_LABOUR_REPORT, 2);
    bench_scene_state scene = scene_of(no_arguments);
    staff_answered_report answered;
    scene.time_us = INT64_MIN;
    CHECK(test, direct_month_required(&scene, &call));
    scene.time_us = INT64_MAX;
    CHECK(test, direct_month_required(&scene, &call));
    scene.time_us = 0;
    CHECK(test, direct_month_required(&scene, &call));
    scene.time_us = ask_labour_bench_at("2026-11-30", 23, 0) * 1000000;
    labour_bench_direct(&scene, &call, &book);
    memcpy(&answered, book.bytes, sizeof answered);
    CHECK_EQ_I64(test, answered.from_day, ask_labour_bench_day("2026-11-01"));
    CHECK_EQ_I64(test, answered.to_day, ask_labour_bench_day("2026-11-30"));
}

static bool dropped_directly(const call_request *call) {
    bench_scene_state scene = scene_of(no_arguments);
    book.without_state = false;
    labour_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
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
    call_request call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_the_shift_tools_and_tools_past_the_labour_tools_are_silent(ctest_t *test) {
    CHECK(test, bench_world("2026-12-01", 10));
    for (uint16_t tool = 0; tool < ASK_LABOUR_FIRST; tool++) CHECK(test, labour_bench_silent(tool, no_arguments));
    for (uint16_t tool = ASK_LABOUR_FIRST + ASK_LABOUR_TOOLS; tool <= CALL_TOOL_MAX; tool++) {
        CHECK(test, labour_bench_silent(tool, no_arguments));
    }
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = labour_bench_call(STAFF_TOOL_LIST_CONTRACTS, 2);
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint16_t kind = 0;
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK_EQ_I64(test, labour_bench_send(&call, no_arguments, 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, labour_bench_outputs(), 1);
    CHECK(test, labour_bench_output(0, &kind, &payload, &bytes));
    CHECK(test, payload != NULL && bytes >= sizeof call && memcmp(payload, &call, sizeof call) == 0);
}

static const char *const one_of_each[ASK_LABOUR_TOOLS] = {
    "{}",
    "{\"person\":2,\"kind\":\"civil\",\"start_date\":\"2026-10-01\"}",
    "{\"position\":\"Bar\",\"role\":\"bar\"}",
    "{}",
    "{}",
    "{\"month\":\"2026-11\"}",
    "{\"month\":\"2026-11\",\"part\":\"hours\"}"};

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const uint16_t kinds[ASK_LABOUR_TOOLS] = {
        STAFF_ANSWERED_RECORDS, STAFF_CONTRACTS_PUT,   STAFF_CONTRACTS_PUT_ROLE, STAFF_ANSWERED_REPORT,
        STAFF_ANSWERED_REPORT,  STAFF_ANSWERED_RECORDS, STAFF_ANSWERED_RECORDS};
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint16_t kind = 0;
    CHECK(test, bench_world("2026-12-01", 10));
    for (uint16_t index = 0; index < ASK_LABOUR_TOOLS; index++) {
        CHECK_EQ_I64(test, labour_bench_ask((uint16_t)(ASK_LABOUR_FIRST + index), one_of_each[index]), EVTEST_OK);
        CHECK_EQ_U64(test, labour_bench_outputs(), 1);
        CHECK(test, labour_bench_output(0, &kind, &payload, &bytes));
        CHECK_EQ_U64(test, kind, kinds[index]);
    }
}

CTEST_SUITE("ask_labour_call",
            {"missing_state_scratch_or_tail_answers_the_failure", t_missing_state_scratch_or_tail_answers_the_failure},
            {"with_state_and_scratch_the_direct_call_reads", t_with_state_and_scratch_the_direct_call_reads},
            {"a_step_time_outside_the_calendar_needs_a_month", t_a_step_time_outside_the_calendar_needs_a_month},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"the_shift_tools_and_tools_past_the_labour_tools_are_silent",
             t_the_shift_tools_and_tools_past_the_labour_tools_are_silent},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record})
