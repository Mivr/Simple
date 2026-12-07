#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

static ask_bench_book book;

static const char internal_failure[] = "the reservations are not available";

static bool direct_broken(const ask_bench_book *seen, const call_request *call) {
    reservations_answered answered;
    if (seen->commits != 1u || seen->reserved_kind != RESERVATIONS_ANSWERED) return false;
    if (seen->reserved_bytes != RESERVATIONS_ANSWERED_BYTES + strlen(internal_failure)) return false;
    memcpy(&answered, seen->bytes, sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.outcome != RESERVATIONS_OUTCOME_REFUSED) return false;
    return memcmp(seen->bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0;
}

static void t_missing_slices_and_bind_problems_are_reported(ctest_t *test) {
    static const char arguments[] = "{\"date\":\"2026-12-05\"}";
    call_request call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, sizeof arguments - 1u);
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                             .scratch_bytes = sizeof(reservations_ask_scratch)};
    book.without_state = true;
    reserve_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    book.without_state = false;
    scene.scratch_bytes = 0;
    reserve_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    scene.scratch_bytes = sizeof(reservations_ask_scratch) - 1u;
    reserve_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
    scene.tail_bytes = sizeof arguments - 2u;
    scene.scratch_bytes = sizeof(reservations_ask_scratch);
    reserve_ask_bench_direct(&scene, &call, &book);
    CHECK(test, direct_broken(&book, &call));
}

static void t_with_state_and_scratch_the_direct_call_reads(ctest_t *test) {
    static const char arguments[] = "{\"date\":\"2026-12-05\"}";
    call_request call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, sizeof arguments - 1u);
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                             .scratch_bytes = sizeof(reservations_ask_scratch)};
    book.without_state = false;
    reserve_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_kind, RESERVATIONS_ANSWERED);
    CHECK_EQ_U64(test, book.reserved_bytes, RESERVATIONS_ANSWERED_BYTES);
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *test) {
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_broken(RESERVATIONS_TOOL_LIST, "[]"));
    CHECK(test, reserve_ask_bench_broken(RESERVATIONS_TOOL_LIST, "null"));
    CHECK(test, reserve_ask_bench_broken(RESERVATIONS_TOOL_GET, "{\"reservation_id\":1,\"reservation_id\":2}"));
    CHECK(test, reserve_ask_bench_broken(RESERVATIONS_TOOL_BOOK, "{"));
    CHECK(test, reserve_ask_bench_broken(RESERVATIONS_TOOL_BOOK, ""));
}

static void t_a_tool_past_the_six_is_broken(ctest_t *test) {
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_broken(RESERVATIONS_TOOL_COUNT, "{}"));
    CHECK(test, reserve_ask_bench_broken(CALL_TOOL_MAX, "{}"));
}

static bool dropped_directly(const call_request *call) {
    ask_bench_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2,
                             .scratch_bytes = sizeof(reservations_ask_scratch)};
    book.without_state = false;
    reserve_ask_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_ticket_outside_its_ranges_is_dropped(ctest_t *test) {
    call_request call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, 2);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, 2);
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
    call_request call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, 2);
    call.address.system = 0;
    CHECK(test, dropped_directly(&call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped_directly(&call));
    call.address.slot = 0;
    CHECK(test, dropped_directly(&call));
    call = reserve_ask_bench_call(RESERVATIONS_TOOL_LIST, CALL_ARGS_MAX + 1u);
    CHECK(test, dropped_directly(&call));
}

static void t_unknown_keys_are_echoed_as_resvtool_echoed_them(ctest_t *test) {
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"\":1}", "unknown argument -\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"a\\u007fb\":1}", "unknown argument a\x7f" "b\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK, "{\"x\\u0001\":1,\"date\":5}", "unknown argument x \n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_CANCEL, "{\"reason\":\"r\",\"action\":\"x\"}",
                                  "unknown argument action\n"));
}

static void t_a_stored_call_is_answered_with_its_prefix(ctest_t *test) {
    call_request call = reserve_ask_bench_call(RESERVATIONS_TOOL_GET, 2);
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    CHECK(test, ask_bench_standard());
    CHECK_EQ_I64(test, reserve_ask_bench_send(&call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_outputs(), 1);
    CHECK(test, ask_bench_output_payload(0, &payload, &bytes));
    CHECK(test, payload != NULL && bytes >= sizeof call && memcmp(payload, &call, sizeof call) == 0);
}

static const char book_arguments[] =
    "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"b\",\"party_size\":3,\"arrival\":\"23:15\","
    "\"guest_name\":\"C\"}";

static void t_every_tool_answers_with_one_record(ctest_t *test) {
    static const char *const arguments[RESERVATIONS_TOOL_COUNT] = {
        "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\",\"party_size\":3}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\",\"reason\":\"r\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"}",
        book_arguments};
    static const uint16_t kinds[RESERVATIONS_TOOL_COUNT] = {RESERVATIONS_ANSWERED, RESERVATIONS_ANSWERED,
                                                            RESERVATIONS_UPDATE,   RESERVATIONS_CANCEL,
                                                            RESERVATIONS_REINSTATE, RESERVATIONS_BOOK};
    CHECK(test, ask_bench_seeded());
    for (uint16_t tool = 0; tool < RESERVATIONS_TOOL_COUNT; tool++) {
        CHECK_EQ_I64(test, ask_bench_ask(tool, arguments[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, ask_bench_outputs(), 1);
        CHECK_EQ_U64(test, ask_bench_output_kind(0), kinds[tool]);
    }
}

CTEST_SUITE("reservations_ask_call",
            {"missing_slices_and_bind_problems_are_reported", t_missing_slices_and_bind_problems_are_reported},
            {"with_state_and_scratch_the_direct_call_reads", t_with_state_and_scratch_the_direct_call_reads},
            {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
            {"a_tool_past_the_six_is_broken", t_a_tool_past_the_six_is_broken},
            {"a_ticket_outside_its_ranges_is_dropped", t_a_ticket_outside_its_ranges_is_dropped},
            {"an_address_outside_its_ranges_is_dropped", t_an_address_outside_its_ranges_is_dropped},
            {"unknown_keys_are_echoed_as_resvtool_echoed_them", t_unknown_keys_are_echoed_as_resvtool_echoed_them},
            {"a_stored_call_is_answered_with_its_prefix", t_a_stored_call_is_answered_with_its_prefix},
            {"every_tool_answers_with_one_record", t_every_tool_answers_with_one_record})
