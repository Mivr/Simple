#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_direct.h"

static resv_book before;
static direct_sink sink;

static bench_booking booking(void) {
    return (bench_booking){.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    bench_booking asked = booking();
    CHECK(test, bench_open_night());
    memcpy(&before, resv_change_bench_book(), sizeof before);
    resv_change_bench_refusing(true);
    CHECK_EQ_I64(test, bench_book_request(&asked), EVTEST_REFUSED);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 1);
    CHECK_EQ_U64(test, resv_change_bench_kind(0), EV_KIND_STEP_REFUSED);
    CHECK_EQ_I64(test, memcmp(&before, resv_change_bench_book(), sizeof before), 0);
    CHECK_EQ_U64(test, bench_last_change(), 0);
    CHECK_EQ_U64(test, resv_change_bench_book()->n_records, 1);
    CHECK(test, resv_entry_of(resv_change_bench_book(), 1) == NULL);
    resv_change_bench_refusing(false);
    CHECK_EQ_I64(test, bench_book_request(&asked), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, bench_requested(0).change, 1);
    CHECK_EQ_U64(test, resv_entry_of(resv_change_bench_book(), 1)->state, RESV_ENTRY_WAITING);
}

static void t_a_refused_cancel_leaves_no_change_waiting(ctest_t *test) {
    resv_view_row row;
    uint8_t identity[16];
    CHECK(test, bench_open_night());
    resv_change_bench_id(identity, 1);
    resv_change_bench_refusing(true);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_REFUSED);
    CHECK(test, resv_view(resv_change_bench_book(), identity, &row));
    CHECK_EQ_U64(test, row.core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, row.mark, RESV_IN_SYNC);
    resv_change_bench_refusing(false);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK(test, resv_view(resv_change_bench_book(), identity, &row));
    CHECK_EQ_U64(test, row.core.status, RESERVATIONS_STATUS_CANCELLED);
    CHECK_EQ_U64(test, row.mark, RESV_MARK_WAITING);
}

static void t_a_refused_step_with_a_forgotten_change_keeps_the_change(ctest_t *test) {
    CHECK(test, resv_change_bench_open());
    CHECK(test, bench_add_event(1, BENCH_EVENT_START, BENCH_EVENT_END));
    CHECK(test, bench_seed_many(1, 16));
    for (unsigned index = 1; index <= RESV_ENTRIES_CAP; index++) {
        bench_update update = {.reservation = 1 + index % 16, .fields = RESERVATIONS_CHANGE_PARTY, .party = 5};
        CHECK_EQ_I64(test, bench_update_request(&update), EVTEST_OK);
    }
    CHECK_EQ_I64(test, resv_change_bench_apply(1), EVTEST_OK);
    resv_change_bench_refusing(true);
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 2, .fields = RESERVATIONS_CHANGE_PARTY, .party = 4}),
                 EVTEST_REFUSED);
    CHECK(test, resv_entry_of(resv_change_bench_book(), 1) != NULL);
    CHECK_EQ_U64(test, resv_change_bench_book()->last_change, RESV_ENTRIES_CAP);
    resv_change_bench_refusing(false);
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 2, .fields = RESERVATIONS_CHANGE_PARTY, .party = 4}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, bench_forgotten(0), 1);
}

static uint32_t direct_outputs(const reservations_reinstate *request) {
    direct_call call = {.kind = RESERVATIONS_REINSTATE, .payload = request, .payload_bytes = sizeof *request,
                        .time_us = resv_change_bench_seconds(BENCH_NOW)};
    resv_change_direct_run(&call, &sink);
    return sink.commits;
}

static void t_a_call_outside_its_ranges_is_dropped_with_no_answer(ctest_t *test) {
    reservations_reinstate request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE)};
    CHECK(test, bench_open_night());
    CHECK(test, bench_seed_cancelled(2, 1, "booth-2"));
    resv_change_bench_id(request.reservation, 2);
    CHECK_EQ_U64(test, direct_outputs(&request), 2);
    request.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE);
    request.call.ticket.caller = 0;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call.ticket.caller = CALL_CALLER_LOGGED + 1;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE);
    request.call.address.system = 0;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
}

static void t_a_call_with_a_bad_slot_or_size_or_reserved_byte_is_dropped(ctest_t *test) {
    reservations_reinstate request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE)};
    CHECK(test, bench_open_night());
    resv_change_bench_id(request.reservation, 1);
    request.call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE);
    request.call.address.system = CALL_SYSTEM_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE);
    request.call.args_bytes = CALL_ARGS_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE);
    request.call.ticket.reserved = 1;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
    request.call.address.slot = 0;
    CHECK_EQ_U64(test, direct_outputs(&request), 0);
}

static void t_a_handler_without_its_state_answers_nothing(ctest_t *test) {
    reservations_reinstate request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE)};
    direct_call call = {.kind = RESERVATIONS_REINSTATE, .payload = &request, .payload_bytes = sizeof request,
                        .time_us = resv_change_bench_seconds(BENCH_NOW), .without_state = true};
    CHECK(test, bench_open_night());
    resv_change_bench_id(request.reservation, 1);
    resv_change_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.commits, 0);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_every_request_ends_in_one_answer_that_copies_the_call(ctest_t *test) {
    call_request call = resv_change_bench_call(RESERVATIONS_TOOL_CANCEL);
    reservations_answered answered;
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    answered = bench_answered(resv_change_bench_outputs() - 1);
    CHECK_EQ_MEM(test, &answered.call, sizeof call, &call, sizeof call);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_kind(resv_change_bench_outputs() - 1), RESERVATIONS_ANSWERED);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_answered(1).outcome, RESERVATIONS_OUTCOME_REFUSED);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    bench_booking asked = booking();
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&asked), EVTEST_OK);
    CHECK_EQ_I64(test, resv_change_bench_apply(1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_PARTY, .party = 4}),
                 EVTEST_OK);
    CHECK_EQ_I64(test, resv_change_bench_fail(2, "website: busy"), EVTEST_OK);
    memcpy(&before, resv_change_bench_book(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(resv_change_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, memcmp(&before, resv_change_bench_book(), sizeof before), 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW + 5000));
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW + 10));
    CHECK_EQ_I64(test, bench_reinstate_request(1), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, bench_requested(0).change, 2);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    bench_booking asked = booking();
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(INT64_MIN);
    CHECK_EQ_I64(test, bench_book_request(&asked), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_last_change(), 0);
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW));
    CHECK_EQ_I64(test, bench_book_request(&asked), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

CTEST_SUITE("resv_change_open",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_cancel_leaves_no_change_waiting", t_a_refused_cancel_leaves_no_change_waiting},
            {"a_refused_step_with_a_forgotten_change_keeps_the_change", t_a_refused_step_with_a_forgotten_change_keeps_the_change},
            {"a_call_outside_its_ranges_is_dropped_with_no_answer", t_a_call_outside_its_ranges_is_dropped_with_no_answer},
            {"a_call_with_a_bad_slot_or_size_or_reserved_byte_is_dropped",
             t_a_call_with_a_bad_slot_or_size_or_reserved_byte_is_dropped},
            {"a_handler_without_its_state_answers_nothing", t_a_handler_without_its_state_answers_nothing},
            {"every_request_ends_in_one_answer_that_copies_the_call", t_every_request_ends_in_one_answer_that_copies_the_call},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it", t_a_step_of_unknown_time_decides_nothing_that_needs_it})
