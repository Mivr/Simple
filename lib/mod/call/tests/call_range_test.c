#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { START = 7, SYSTEM = 16, SCOPE = 5, NUMBER = 16 };

static bool open_place(void) {
    return call_bench_open(NUMBER, SYSTEM, SCOPE) && call_bench_fold_started(START) == EVTEST_OK;
}

static call_request own_request(void) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    request.args_bytes = 2;
    return request;
}

static void check_forwarded(ctest_t *test, const call_request *request, bool stored) {
    evtest_rc sent = stored ? call_bench_send_stored(request, "{}", 2) : call_bench_send(request, "{}", 2);
    CHECK_EQ_I64(test, sent, EVTEST_OK);
    CHECK(test, call_bench_is_asked(request, "{}", 2));
}

static void check_invalid(ctest_t *test, const call_request *request, bool stored) {
    evtest_rc sent;
    CHECK(test, open_place());
    sent = stored ? call_bench_send_stored(request, "{}", 2) : call_bench_send(request, "{}", 2);
    CHECK_EQ_I64(test, sent, EVTEST_INVALID);
    CHECK(test, call_bench_silent());
}

static void check_dropped(ctest_t *test, const call_request *request) {
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send_stored(request, "{}", 2), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_U64(test, evtest_refusal(&call_bench_kit()->bench), EV_REFUSED_NONE);
}

static void t_tool_at_both_edges_is_unwrapped_and_one_past_is_dropped(ctest_t *test) {
    call_request request = own_request();
    CHECK(test, open_place());
    for (uint16_t tool = 0; tool <= CALL_TOOL_MAX; tool += CALL_TOOL_MAX) {
        request.ticket.tool = tool;
        check_forwarded(test, &request, false);
        check_forwarded(test, &request, true);
    }
    for (uint32_t tool = CALL_TOOL_MAX + 1; tool <= UINT16_MAX; tool += UINT16_MAX - CALL_TOOL_MAX - 1) {
        request.ticket.tool = (uint16_t)tool;
        check_invalid(test, &request, false);
        check_dropped(test, &request);
    }
}

static void t_caller_at_both_edges_is_unwrapped_and_one_past_is_dropped(ctest_t *test) {
    static const uint8_t past[] = {0, 4, 5, 127, 255};
    call_request request = own_request();
    CHECK(test, open_place());
    for (uint8_t caller = CALL_CALLER_PERSON; caller <= CALL_CALLER_LOGGED; caller++) {
        request.ticket.caller = caller;
        check_forwarded(test, &request, false);
    }
    for (size_t index = 0; index < sizeof past; index++) {
        request.ticket.caller = past[index];
        check_invalid(test, &request, false);
        check_dropped(test, &request);
    }
}

static void t_a_nonzero_reserved_byte_is_refused_before_the_module(ctest_t *test) {
    call_request request = own_request();
    CHECK(test, open_place());
    request.ticket.reserved = 1;
    check_invalid(test, &request, false);
    check_invalid(test, &request, true);
    request.ticket.reserved = 255;
    check_invalid(test, &request, true);
}

static void t_system_at_both_edges_is_unwrapped_and_one_past_is_silent(ctest_t *test) {
    CHECK(test, call_bench_open(1, 1, 1) && call_bench_fold_started(START) == EVTEST_OK);
    for (uint16_t system = 0; system <= 17; system++) {
        call_request request = call_bench_envelope(system, 1, START);
        CHECK_EQ_I64(test, call_bench_send_stored(&request, NULL, 0), EVTEST_OK);
        CHECK(test, system == 1 ? call_bench_is_asked(&request, NULL, 0) : call_bench_silent());
    }
    CHECK(test, open_place());
    for (uint16_t system = 15; system <= 17; system++) {
        call_request request = call_bench_envelope(system, SCOPE, START);
        CHECK_EQ_I64(test, call_bench_send_stored(&request, NULL, 0), EVTEST_OK);
        CHECK(test, system == SYSTEM ? call_bench_is_asked(&request, NULL, 0) : call_bench_silent());
    }
}

static void t_slot_at_both_edges_is_unwrapped_and_one_past_is_silent(ctest_t *test) {
    for (uint16_t scope = 1; scope <= 5; scope += 4) {
        CHECK(test, call_bench_open(2, 2, scope) && call_bench_fold_started(START) == EVTEST_OK);
        for (uint16_t slot = 0; slot <= 6; slot++) {
            call_request request = call_bench_envelope(2, slot, START);
            CHECK_EQ_I64(test, call_bench_send_stored(&request, NULL, 0), EVTEST_OK);
            CHECK(test, slot == scope ? call_bench_is_asked(&request, NULL, 0) : call_bench_silent());
        }
    }
}

static void t_fresh_envelopes_with_system_or_slot_past_the_range_are_invalid(ctest_t *test) {
    call_request request = own_request();
    CHECK(test, open_place());
    request.address.system = 0;
    check_invalid(test, &request, false);
    request.address.system = 17;
    check_invalid(test, &request, false);
    request = own_request();
    request.address.slot = 0;
    check_invalid(test, &request, false);
    request.address.slot = 6;
    check_invalid(test, &request, false);
}

static void t_args_bytes_at_the_largest_is_unwrapped_and_one_past_is_invalid(ctest_t *test) {
    static unsigned char tail[CALL_ARGS_MAX + 2];
    call_request request = own_request();
    CHECK(test, open_place());
    request.args_bytes = CALL_ARGS_MAX;
    CHECK_EQ_I64(test, call_bench_send_stored(&request, tail, CALL_ARGS_MAX), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, tail, CALL_ARGS_MAX));
    request.args_bytes = CALL_ARGS_MAX + 1;
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send_stored(&request, tail, CALL_ARGS_MAX + 1), EVTEST_INVALID);
    CHECK(test, call_bench_silent());
    request.args_bytes = UINT32_MAX;
    CHECK_EQ_I64(test, call_bench_send_stored(&request, tail, 2), EVTEST_INVALID);
    CHECK(test, call_bench_silent());
}

static void t_person_and_conn_have_no_range_and_pass_through(ctest_t *test) {
    call_request request = own_request();
    CHECK(test, open_place());
    request.ticket.person = UINT32_MAX;
    request.ticket.conn = UINT64_MAX;
    check_forwarded(test, &request, false);
    request.ticket.person = 0;
    request.ticket.conn = 0;
    check_forwarded(test, &request, true);
}

CTEST_SUITE("call_range",
            {"tool_edges_unwrap_and_one_past_is_dropped_even_when_stored",
             t_tool_at_both_edges_is_unwrapped_and_one_past_is_dropped},
            {"caller_edges_unwrap_and_one_past_is_dropped_even_when_stored",
             t_caller_at_both_edges_is_unwrapped_and_one_past_is_dropped},
            {"a_nonzero_reserved_byte_is_refused_before_the_module",
             t_a_nonzero_reserved_byte_is_refused_before_the_module},
            {"system_at_both_edges_is_unwrapped_and_one_past_is_silent",
             t_system_at_both_edges_is_unwrapped_and_one_past_is_silent},
            {"slot_at_both_edges_is_unwrapped_and_one_past_is_silent",
             t_slot_at_both_edges_is_unwrapped_and_one_past_is_silent},
            {"fresh_envelopes_with_system_or_slot_past_the_range_are_invalid",
             t_fresh_envelopes_with_system_or_slot_past_the_range_are_invalid},
            {"args_bytes_at_the_largest_is_unwrapped_and_one_past_is_invalid",
             t_args_bytes_at_the_largest_is_unwrapped_and_one_past_is_invalid},
            {"person_and_conn_have_no_range_and_pass_through", t_person_and_conn_have_no_range_and_pass_through})
