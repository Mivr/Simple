#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { START = 3, SYSTEM = 6, SCOPE = 1, NUMBER = 6 };

static bool open_place(void) {
    return call_bench_open(NUMBER, SYSTEM, SCOPE) && call_bench_fold_started(START) == EVTEST_OK;
}

static evtest_rc deliver_at(int64_t time_us, bool stored) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    evtest_event event;
    request.args_bytes = 4;
    event = call_bench_event(&request, "{\"k\"", 4);
    event.time_us = time_us;
    event.stored = stored;
    return evtest_kit_deliver(call_bench_kit(), &event);
}

static bool output_has_time(int64_t time_us) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    if (!evtest_output(&call_bench_kit()->bench, 0, &head, &payload)) return false;
    return head.time_us == time_us && evtest_output_count(&call_bench_kit()->bench) == 1;
}

static void t_the_output_has_the_time_of_the_envelope(ctest_t *test) {
    static const int64_t times[] = {0, 1, 123456789012, INT64_MAX, -5, INT64_MIN + 1, INT64_MIN};
    CHECK(test, open_place());
    for (size_t index = 0; index < sizeof times / sizeof times[0]; index++) {
        CHECK_EQ_I64(test, deliver_at(times[index], false), EVTEST_OK);
        CHECK(test, output_has_time(times[index]));
        CHECK_EQ_I64(test, deliver_at(times[index], true), EVTEST_OK);
        CHECK(test, output_has_time(times[index]));
    }
}

static void t_an_envelope_with_unknown_time_is_unwrapped_with_unknown_time(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, open_place());
    CHECK_EQ_I64(test, deliver_at(INT64_MIN, true), EVTEST_OK);
    CHECK(test, evtest_output(&call_bench_kit()->bench, 0, &head, &payload));
    CHECK(test, !ev_time_known(&head));
}

static void t_the_asked_bytes_do_not_depend_on_the_time(ctest_t *test) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    request.args_bytes = 4;
    CHECK(test, open_place());
    CHECK_EQ_I64(test, deliver_at(10, true), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, "{\"k\"", 4));
    CHECK_EQ_I64(test, deliver_at(INT64_MAX, true), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, "{\"k\"", 4));
}

static void t_the_output_is_caused_by_the_envelope_in_the_same_step(ctest_t *test) {
    uint64_t cause;
    CHECK(test, open_place());
    cause = evtest_next_seq(&call_bench_kit()->bench);
    CHECK_EQ_I64(test, deliver_at(55000, true), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&call_bench_kit()->bench, cause, 55000));
    CHECK(test, !evtest_outputs_caused_by(&call_bench_kit()->bench, cause, 55001));
}

static void t_a_step_with_an_old_stamp_keeps_the_old_stamp(ctest_t *test) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    evtest_event event;
    request.args_bytes = 4;
    CHECK(test, call_bench_open_stepping(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), START, 2000000), EVTEST_OK);
    event = call_bench_event(&request, "{\"k\"", 4);
    event.stored = true;
    event.time_us = 1000;
    CHECK_EQ_I64(test, evtest_kit_step(call_bench_kit(), &event), EVTEST_OK);
    CHECK(test, output_has_time(1000));
}

static void t_a_dropped_envelope_leaves_no_output_at_any_time(ctest_t *test) {
    call_request request = call_bench_envelope(SYSTEM + 1, SCOPE, START);
    evtest_event event;
    request.args_bytes = 4;
    CHECK(test, open_place());
    event = call_bench_event(&request, "{\"k\"", 4);
    event.time_us = INT64_MIN;
    CHECK_EQ_I64(test, evtest_kit_deliver(call_bench_kit(), &event), EVTEST_OK);
    CHECK(test, call_bench_silent());
}

CTEST_SUITE("call_time",
            {"the_output_has_the_time_of_the_envelope", t_the_output_has_the_time_of_the_envelope},
            {"an_envelope_with_unknown_time_is_unwrapped_with_unknown_time",
             t_an_envelope_with_unknown_time_is_unwrapped_with_unknown_time},
            {"the_asked_bytes_do_not_depend_on_the_time", t_the_asked_bytes_do_not_depend_on_the_time},
            {"the_output_is_caused_by_the_envelope_in_the_same_step",
             t_the_output_is_caused_by_the_envelope_in_the_same_step},
            {"a_step_with_an_old_stamp_keeps_the_old_stamp", t_a_step_with_an_old_stamp_keeps_the_old_stamp},
            {"a_dropped_envelope_leaves_no_output_at_any_time", t_a_dropped_envelope_leaves_no_output_at_any_time})
