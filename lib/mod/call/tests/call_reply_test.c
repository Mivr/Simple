#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { SYSTEM = 2, SCOPE = 3, NUMBER = 2, START = 4, REPLY_BYTES = CALL_REPLY_BYTES + 5 };

static evtest_rc send_reply(uint64_t conn, bool stored) {
    unsigned char bytes[REPLY_BYTES] = {0};
    call_reply reply = {.conn = conn, .is_error = 0, .overflow = 0, .rows = 1, .bytes = 5};
    evtest_event event = {.kind = call_bench_reply_kind(SCOPE), .len = sizeof bytes, .payload = bytes, .time_us = 77,
                          .stored = stored};
    memcpy(bytes, &reply, sizeof reply);
    memcpy(bytes + sizeof reply, "rows!", 5);
    return evtest_kit_deliver(call_bench_kit(), &event);
}

static bool open_place(void) {
    return call_bench_open_stepping(NUMBER, SYSTEM, SCOPE) && evtest_kit_start(call_bench_kit(), START, 10) == EVTEST_OK;
}

static void t_a_reply_is_not_handled_by_the_module(ctest_t *test) {
    CHECK(test, open_place());
    CHECK_EQ_I64(test, send_reply(1, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, send_reply(1, true), EVTEST_NOT_HANDLED);
    CHECK(test, call_bench_silent());
}

static void t_a_reply_for_a_call_never_unwrapped_changes_nothing(ctest_t *test) {
    CHECK(test, open_place());
    CHECK_EQ_I64(test, send_reply(UINT64_MAX, true), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, call_bench_starts(), START);
    CHECK(test, call_bench_silent());
}

static void t_a_repeated_reply_changes_nothing(ctest_t *test) {
    CHECK(test, open_place());
    CHECK_EQ_I64(test, send_reply(5, true), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, send_reply(5, true), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, call_bench_starts(), START);
    CHECK(test, call_bench_silent());
}

static void t_a_reply_after_a_restart_changes_nothing(ctest_t *test) {
    CHECK(test, open_place());
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), START + 1, 20), EVTEST_OK);
    CHECK_EQ_I64(test, send_reply(5, true), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, call_bench_starts(), START + 1);
    CHECK(test, call_bench_silent());
}

static void t_a_stored_reply_folded_into_the_module_changes_nothing(ctest_t *test) {
    unsigned char bytes[REPLY_BYTES] = {0};
    call_reply reply = {.conn = 9, .is_error = 1, .overflow = 1, .rows = 65535, .bytes = 5};
    evtest_event event = {.kind = call_bench_reply_kind(SCOPE), .len = sizeof bytes, .payload = bytes, .time_us = 3,
                          .stored = true};
    memcpy(bytes, &reply, sizeof reply);
    CHECK(test, open_place());
    CHECK_EQ_I64(test, evtest_kit_fold(call_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, call_bench_starts(), START);
}

static void t_the_module_does_not_handle_its_own_output(ctest_t *test) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    evtest_event event;
    CHECK(test, open_place());
    request.args_bytes = 2;
    event = call_bench_event(&request, "{}", 2);
    event.kind = call_bench_asked_kind(SCOPE);
    CHECK_EQ_I64(test, evtest_kit_deliver(call_bench_kit(), &event), EVTEST_NOT_HANDLED);
    CHECK(test, call_bench_silent());
}

static void t_the_module_waits_for_nothing_so_no_start_or_tick_is_handled(ctest_t *test) {
    ev_started started = {.starts = 9};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started, .time_us = 1};
    CHECK(test, open_place());
    CHECK_EQ_I64(test, evtest_kit_deliver(call_bench_kit(), &event), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, call_bench_starts(), START);
    CHECK_EQ_U64(test, call_bench_module(NUMBER)->handler_count, 1);
}

static void t_an_unwrap_emits_asked_and_never_a_reply(ctest_t *test) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    ev_head head = {0};
    const unsigned char *payload = NULL;
    request.args_bytes = 2;
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send_stored(&request, "{}", 2), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&call_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&call_bench_kit()->bench, 0, &head, &payload));
    CHECK(test, head.kind != call_bench_reply_kind(SCOPE));
    CHECK_EQ_U64(test, head.kind, call_bench_asked_kind(SCOPE));
}

CTEST_SUITE("call_reply",
            {"a_reply_is_not_handled_by_the_module", t_a_reply_is_not_handled_by_the_module},
            {"a_reply_for_a_call_never_unwrapped_changes_nothing", t_a_reply_for_a_call_never_unwrapped_changes_nothing},
            {"a_repeated_reply_changes_nothing", t_a_repeated_reply_changes_nothing},
            {"a_reply_after_a_restart_changes_nothing", t_a_reply_after_a_restart_changes_nothing},
            {"a_stored_reply_folded_into_the_module_changes_nothing",
             t_a_stored_reply_folded_into_the_module_changes_nothing},
            {"the_module_does_not_handle_its_own_output", t_the_module_does_not_handle_its_own_output},
            {"the_module_waits_for_nothing_so_no_start_or_tick_is_handled",
             t_the_module_waits_for_nothing_so_no_start_or_tick_is_handled},
            {"an_unwrap_emits_asked_and_never_a_reply", t_an_unwrap_emits_asked_and_never_a_reply})
